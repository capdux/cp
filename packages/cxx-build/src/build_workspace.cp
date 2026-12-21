// Workspace/Cargo environment integration, `.d` depfile generator, `CXXBRIDGE_FLAGS` parser,
// and structured multi-bridge build summary reporting for `cxx-build`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { CcBuildPlan } from "./build_api.cp";
import { MaterializeStats } from "./build_linker_and_export.cp";
import { computeBuildFingerprint } from "./build_cc_driver.cp";

pub struct CxxBridgeFlagSet {
    pub flags: std.ArrayList([]u8);

    pub static fn init(): CxxBridgeFlagSet {
        return CxxBridgeFlagSet{
            .flags = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (f of _.flags.items) unsafe { alloc.free(f); }
        _.flags.deinit(alloc);
    }

    /// Parses space-separated `CXXBRIDGE_FLAGS` environment variable tokens.
    pub static fn parseEnv(alloc: std.mem.Allocator, raw: []const u8): !CxxBridgeFlagSet {
        let set = CxxBridgeFlagSet.init();
        errdefer set.deinit(alloc);
        let it = std.mem.tokenizeAny(u8, raw, " \t\r\n");
        while (tok := it.next()) {
            if (tok.len > 0) {
                try set.flags.append(alloc, try unsafe { alloc.dupe(u8, tok) });
            }
        }
        return set;
    }

    pub fn len(): usize {
        return _.flags.items.len;
    }

    pub fn contains(flag: []const u8): bool {
        for (f of _.flags.items) {
            if (std.mem.eql(u8, f, flag)) return true;
        }
        return false;
    }

    pub fn applyToPlan(alloc: std.mem.Allocator, plan: *CcBuildPlan): !void {
        for (f of _.flags.items) {
            try plan.addFlag(alloc, f);
        }
    }
}

pub struct DepFileEntry {
    pub target_path: []u8;
    pub prerequisites: std.ArrayList([]u8);

    pub static fn init(alloc: std.mem.Allocator, target: []const u8): !DepFileEntry {
        return DepFileEntry{
            .target_path = try unsafe { alloc.dupe(u8, target) },
            .prerequisites = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.target_path); }
        for (p of _.prerequisites.items) unsafe { alloc.free(p); }
        _.prerequisites.deinit(alloc);
    }

    pub fn addPrerequisite(*_, alloc: std.mem.Allocator, path: []const u8): !void {
        for (existing of _.prerequisites.items) {
            if (std.mem.eql(u8, existing, path)) return;
        }
        try _.prerequisites.append(alloc, try unsafe { alloc.dupe(u8, path) });
    }

    /// Renders a GNU Make / Ninja compatible `.d` dependency file line.
    pub fn renderAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try appendEscapedDepPath(alloc, &buf, _.target_path);
        try buf.append(alloc, ':');
        for (p of _.prerequisites.items) {
            try buf.append(alloc, ' ');
            try appendEscapedDepPath(alloc, &buf, p);
        }
        try buf.append(alloc, '\n');
        return try buf.toOwnedSlice(alloc);
    }
}

fn appendEscapedDepPath(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), path: []const u8): !void {
    for (c of path) {
        if (c == ' ') {
            try buf.appendSlice(alloc, "\\ ");
        } else if (c == '$') {
            try buf.appendSlice(alloc, "$$");
        } else {
            try buf.append(alloc, c);
        }
    }
}

pub struct BuildSummary {
    pub target_triple: []u8;
    pub artifact_count: usize;
    pub header_count: usize;
    pub source_count: usize;
    pub include_dir_count: usize;
    pub struct_count: usize;
    pub enum_count: usize;
    pub cxx_fn_count: usize;
    pub rust_fn_count: usize;
    pub fingerprint: u64;

    pub static fn fromBuildPlan(alloc: std.mem.Allocator, plan: CcBuildPlan): !BuildSummary {
        let hdrs: usize = 0;
        let srcs: usize = 0;
        let contents = ManagedVec<[]const u8>.init(alloc);

        for (a of plan.artifacts.items) {
            if (a.is_header) {
                hdrs += 1;
            } else {
                srcs += 1;
            }
            try contents.push(a.content);
        }

        return BuildSummary{
            .target_triple = try unsafe { alloc.dupe(u8, plan.target.triple) },
            .artifact_count = plan.artifacts.items.len,
            .header_count = hdrs,
            .source_count = srcs,
            .include_dir_count = plan.include_dirs.items.len,
            .struct_count = plan.total_structs,
            .enum_count = plan.total_enums,
            .cxx_fn_count = plan.total_cxx_fns,
            .rust_fn_count = plan.total_rust_fns,
            .fingerprint = computeBuildFingerprint(contents.items),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.target_triple); }
    }

    pub fn formatReportAlloc(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            alloc,
            "cxx-build[{s}]: artifacts={d} (h={d}, cc={d}), structs={d}, enums={d}, cxx_fns={d}, rust_fns={d}, fp={x}\n",
            .{
                _.target_triple,
                _.artifact_count,
                _.header_count,
                _.source_count,
                _.struct_count,
                _.enum_count,
                _.cxx_fn_count,
                _.rust_fn_count,
                _.fingerprint,
            },
        );
    }
}

pub struct IncrementalCheckResult {
    pub needs_rebuild: bool;
    pub previous_fingerprint: u64;
    pub current_fingerprint: u64;
}

pub fn checkIncrementalRebuild(prev_fp: u64, plan: CcBuildPlan, alloc: std.mem.Allocator): !IncrementalCheckResult {
    let summary = try BuildSummary.fromBuildPlan(alloc, plan);
    defer summary.deinit(alloc);
    return IncrementalCheckResult{
        .needs_rebuild = prev_fp != summary.fingerprint,
        .previous_fingerprint = prev_fp,
        .current_fingerprint = summary.fingerprint,
    };
}

/// Validates that all materialized files in a `CcBuildPlan` have non-empty content and valid paths.
pub fn verifyBuildPlanIntegrity(plan: CcBuildPlan, stats: MaterializeStats): bool {
    if (plan.artifacts.items.len == 0) return false;
    if (stats.total_bytes == 0) return false;
    for (a of plan.artifacts.items) {
        if (a.path.len == 0 || a.content.len == 0) return false;
    }
    return true;
}

/// Normalizes a C++ include prefix so leading/trailing slashes and backslashes are removed.
pub fn sanitizeIncludePrefixAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let buf = OwnedBytes.init(alloc);
    for (c of raw) {
        if (c == '\\') {
            try buf.appendByte('/');
        } else {
            try buf.appendByte(c);
        }
    }
    const owned = try buf.toOwnedSlice();
    defer { unsafe { alloc.free(owned); } }
    const trimmed = std.mem.trim(u8, owned, "/ ");
    return try unsafe { alloc.dupe(u8, trimmed) };
}

/// Returns whether a relative source path ends with a recognized Rust source extension (`.rs`).
pub fn isRustBridgeSourcePath(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".rs");
}

/// Builds a canonical `depfile` entry linking a generated `.cc` file to its source `.rs` and `rust/cxx.h`.
pub fn makeBridgeDepFile(
    alloc: std.mem.Allocator,
    cc_path: []const u8,
    rs_path: []const u8,
    cxx_h_path: []const u8,
): !DepFileEntry {
    let entry = try DepFileEntry.init(alloc, cc_path);
    errdefer entry.deinit(alloc);
    try entry.addPrerequisite(alloc, rs_path);
    try entry.addPrerequisite(alloc, cxx_h_path);
    return entry;
}

/// Extracts crate link name from a `CARGO_PKG_NAME` string by replacing `-` with `_`.
pub fn crateLinkIdentAlloc(alloc: std.mem.Allocator, pkg_name: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, pkg_name) };
    let i: usize = 0;
    while (i < out.len) {
        if (out[i] == '-') out[i] = '_';
        i += 1;
    }
    return out;
}

/// Formats a Cargo `cargo:rustc-link-search=native=<dir>` line for the compiled C++ bridge archive.
pub fn formatLinkSearchDirectiveAlloc(alloc: std.mem.Allocator, out_dir: []const u8): ![]u8 {
    return try std.fmt.allocPrint(alloc, "cargo:rustc-link-search=native={s}", .{out_dir});
}

/// Formats a Cargo `cargo:rustc-link-lib=static=<lib>` line for the compiled C++ bridge archive.
pub fn formatStaticLinkLibDirectiveAlloc(alloc: std.mem.Allocator, lib_name: []const u8): ![]u8 {
    return try std.fmt.allocPrint(alloc, "cargo:rustc-link-lib=static={s}", .{lib_name});
}

/// Checks if a C++ standard string is supported by `cxx-build` (`c++11`, `c++14`, `c++17`, `c++20`, `c++23`).
pub fn isSupportedCxxStd(std_ver: []const u8): bool {
    return std.mem.eql(u8, std_ver, "c++11")
        || std.mem.eql(u8, std_ver, "c++14")
        || std.mem.eql(u8, std_ver, "c++17")
        || std.mem.eql(u8, std_ver, "c++20")
        || std.mem.eql(u8, std_ver, "c++23")
        || std.mem.eql(u8, std_ver, "gnu++11")
        || std.mem.eql(u8, std_ver, "gnu++14")
        || std.mem.eql(u8, std_ver, "gnu++17")
        || std.mem.eql(u8, std_ver, "gnu++20");
}

/// Returns the default C++ standard library link name for a target triple (`stdc++` on Linux, `c++` on Apple).
pub fn defaultCppStdlibForTriple(triple: []const u8): ([]const u8)? {
    if (std.mem.indexOf(u8, triple, "apple") != null || std.mem.indexOf(u8, triple, "darwin") != null) {
        return "c++";
    }
    if (std.mem.indexOf(u8, triple, "freebsd") != null || std.mem.indexOf(u8, triple, "openbsd") != null) {
        return "c++";
    }
    if (std.mem.indexOf(u8, triple, "msvc") != null) {
        return null;
    }
    if (std.mem.indexOf(u8, triple, "linux") != null || std.mem.indexOf(u8, triple, "gnu") != null) {
        return "stdc++";
    }
    return "stdc++";
}

pub enum CxxBuildErrorKind {
    MissingOutDir,
    IoFailure,
    ParseFailure,
    TypecheckFailure,
    MissingBridgeModule,
    InvalidIncludePrefix,
    UnsupportedCxxStd,
    CompilerNotFound,
}

pub struct CxxBuildError {
    pub kind: CxxBuildErrorKind;
    pub path: []u8;
    pub detail: []u8;

    pub static fn create(
        alloc: std.mem.Allocator,
        kind: CxxBuildErrorKind,
        path: []const u8,
        detail: []const u8,
    ): !CxxBuildError {
        return CxxBuildError{
            .kind = kind,
            .path = try unsafe { alloc.dupe(u8, path) },
            .detail = try unsafe { alloc.dupe(u8, detail) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (_.detail.len > 0) unsafe { alloc.free(_.detail); }
    }

    pub fn codeStr(): []const u8 {
        switch (_.kind) {
            CxxBuildErrorKind.MissingOutDir => return "CXXBUILD_NO_OUT_DIR",
            CxxBuildErrorKind.IoFailure => return "CXXBUILD_IO",
            CxxBuildErrorKind.ParseFailure => return "CXXBUILD_PARSE",
            CxxBuildErrorKind.TypecheckFailure => return "CXXBUILD_TYPECHECK",
            CxxBuildErrorKind.MissingBridgeModule => return "CXXBUILD_NO_BRIDGE",
            CxxBuildErrorKind.InvalidIncludePrefix => return "CXXBUILD_BAD_PREFIX",
            CxxBuildErrorKind.UnsupportedCxxStd => return "CXXBUILD_BAD_STD",
            CxxBuildErrorKind.CompilerNotFound => return "CXXBUILD_NO_COMPILER",
        }
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.path.len > 0) {
            return try std.fmt.allocPrint(alloc, "error[{s}] ({s}): {s}", .{ _.codeStr(), _.path, _.detail });
        }
        return try std.fmt.allocPrint(alloc, "error[{s}]: {s}", .{ _.codeStr(), _.detail });
    }
}

