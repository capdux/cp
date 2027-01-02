// Multi-crate header export planner, cross-crate `DEP_*_CXXBRIDGE_*` resolver,
// VirtualFs synchronization, and static library archive plan builder.
// 1:1 port of dtolnay/cxx `gen/build/src/{out,deps,cfg,cargo}.rs` export & linking logic.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BuildCfg, DependencyHeaders, HeaderDir, HeaderLink } from "./build_cfg.cp";
import { CargoDirectives, OutLayout, joinPathAlloc, normalizeRelPathAlloc } from "./build_cargo.cp";
import { CcBuildPlan } from "./build_api.cp";
import { VirtualFs } from "./bridge_fs_and_diagnostics.cp";
import { RuntimeCcOptions, emitFullCxxRuntimeCcAlloc } from "./bridge_cxx_cc_full.cp";
import { FullHeaderOptions, emitFullCxxHeaderAlloc } from "./bridge_cxx_header_full.cp";

pub struct SymlinkAction {
    pub original: []u8;
    pub link: []u8;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.original); }
        unsafe { alloc.free(_.link); }
    }
}

pub struct HeaderExportPlan {
    pub symlinks: ManagedVec<SymlinkAction>;
    pub exported_dirs: ManagedVec<[]u8>;
    pub cargo_lines: CargoDirectives;

    pub static fn init(): HeaderExportPlan {
        return HeaderExportPlan{
            .symlinks = ManagedVec<SymlinkAction>.init(std.heap.page_allocator),
            .exported_dirs = ManagedVec<[]u8>.init(std.heap.page_allocator),
            .cargo_lines = CargoDirectives.init(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.symlinks.items) s.deinit(alloc);
        _.symlinks.deinit();
        for (d of _.exported_dirs.items) unsafe { alloc.free(d); }
        _.exported_dirs.deinit();
        _.cargo_lines.deinit(alloc);
    }

    pub fn addSymlink(*_, alloc: std.mem.Allocator, orig: []const u8, link: []const u8): !void {
        if (_.symlinks.buf.len == 0) _.symlinks.alloc = alloc;
        try _.symlinks.push(SymlinkAction{
            .original = try unsafe { alloc.dupe(u8, orig) },
            .link = try unsafe { alloc.dupe(u8, link) },
        });
    }

    pub fn addExportedDir(*_, alloc: std.mem.Allocator, dir: []const u8): !void {
        for (existing of _.exported_dirs.items) {
            if (std.mem.eql(u8, existing, dir)) return;
        }
        if (_.exported_dirs.buf.len == 0) _.exported_dirs.alloc = alloc;
        try _.exported_dirs.push(try unsafe { alloc.dupe(u8, dir) });
    }

    pub fn applyToVfs(alloc: std.mem.Allocator, vfs: *VirtualFs): !usize {
        let count: usize = 0;
        for (s of _.symlinks.items) {
            try vfs.symlinkFile(alloc, s.original, s.link);
            count += 1;
        }
        return count;
    }
}

pub fn planHeaderExports(
    alloc: std.mem.Allocator,
    layout: OutLayout,
    cfg: BuildCfg,
    deps: DependencyHeaders,
): !HeaderExportPlan {
    let plan = HeaderExportPlan.init();
    errdefer plan.deinit(alloc);

    try plan.addExportedDir(alloc, layout.include_dir);
    try plan.cargo_lines.exportIncludeDir(alloc, layout.include_dir);

    let prefix_idx: usize = 0;
    for (prefix of cfg.exported_header_prefixes.items) {
        try plan.cargo_lines.exportHeaderLink(alloc, prefix_idx, prefix);
        prefix_idx += 1;
    }

    for (dir of cfg.exported_header_dirs.items) {
        try plan.addExportedDir(alloc, dir.path);
        const norm_prefix = try normalizeRelPathAlloc(alloc, dir.include_prefix);
        defer { unsafe { alloc.free(norm_prefix); } }
        const link_dst = try joinPathAlloc(alloc, layout.include_dir, norm_prefix);
        defer { unsafe { alloc.free(link_dst); } }
        try plan.addSymlink(alloc, dir.path, link_dst);
    }

    for (lnk of cfg.exported_header_links.items) {
        const norm_dst = try normalizeRelPathAlloc(alloc, lnk.dst_rel_path);
        defer { unsafe { alloc.free(norm_dst); } }
        const link_dst = try joinPathAlloc(alloc, layout.include_dir, norm_dst);
        defer { unsafe { alloc.free(link_dst); } }
        try plan.addSymlink(alloc, lnk.src_path, link_dst);
    }

    for (dep of deps.items.items) {
        try plan.addExportedDir(alloc, dep.include_dir);
    }

    return plan;
}

pub struct MaterializeStats {
    pub files_written: usize;
    pub files_unchanged: usize;
    pub symlinks_created: usize;
    pub total_bytes: usize;
}

/// Materializes a `CcBuildPlan` plus full `rust/cxx.h` and `cxx.cc` runtime files into a `VirtualFs`
/// using idempotent `writeIfChanged` semantics (mirrors `gen/build/src/out.rs`).
pub fn materializeBuildPlanToVfs(
    alloc: std.mem.Allocator,
    plan: CcBuildPlan,
    export_plan: HeaderExportPlan,
    out_dir: []const u8,
    vfs: *VirtualFs,
): !MaterializeStats {
    let stats = MaterializeStats{
        .files_written = 0,
        .files_unchanged = 0,
        .symlinks_created = 0,
        .total_bytes = 0,
    };

    for (art of plan.artifacts.items) {
        const changed = try vfs.writeIfChanged(alloc, art.path, art.content);
        if (changed) {
            stats.files_written += 1;
        } else {
            stats.files_unchanged += 1;
        }
        stats.total_bytes += art.content.len;
    }

    // Materialize full `rust/cxx.h` and `cxx.cc` runtime companion
    const full_hdr = try emitFullCxxHeaderAlloc(alloc, FullHeaderOptions.default());
    defer { unsafe { alloc.free(full_hdr); } }
    const full_hdr_path = try joinPathAlloc(alloc, out_dir, "cxxbridge/include/rust/cxx_full.h");
    defer { unsafe { alloc.free(full_hdr_path); } }
    if (try vfs.writeIfChanged(alloc, full_hdr_path, full_hdr)) {
        stats.files_written += 1;
    } else {
        stats.files_unchanged += 1;
    }
    stats.total_bytes += full_hdr.len;

    const full_cc = try emitFullCxxRuntimeCcAlloc(alloc, RuntimeCcOptions.default());
    defer { unsafe { alloc.free(full_cc); } }
    const full_cc_path = try joinPathAlloc(alloc, out_dir, "cxxbridge/sources/cxx.cc");
    defer { unsafe { alloc.free(full_cc_path); } }
    if (try vfs.writeIfChanged(alloc, full_cc_path, full_cc)) {
        stats.files_written += 1;
    } else {
        stats.files_unchanged += 1;
    }
    stats.total_bytes += full_cc.len;

    stats.symlinks_created = try export_plan.applyToVfs(alloc, vfs);
    return stats;
}

pub struct StaticLibArchivePlan {
    pub archive_name: []u8;
    pub object_files: ManagedVec<[]u8>;
    pub link_directives: CargoDirectives;

    pub static fn fromBuildPlan(alloc: std.mem.Allocator, lib_name: []const u8, plan: CcBuildPlan): !StaticLibArchivePlan {
        let out = StaticLibArchivePlan{
            .archive_name = try std.fmt.allocPrint(alloc, "lib{s}.a", .{lib_name}),
            .object_files = ManagedVec<[]u8>.init(alloc),
            .link_directives = CargoDirectives.init(),
        };
        errdefer out.deinit(alloc);

        for (src of plan.cpp_files.items) {
            const obj = try std.fmt.allocPrint(alloc, "{s}.o", .{src});
            try out.object_files.push(obj);
        }

        const link_lib = try std.fmt.allocPrint(alloc, "cargo:rustc-link-lib=static={s}", .{lib_name});
        if (out.link_directives.lines.buf.len == 0) out.link_directives.lines.alloc = alloc;
        try out.link_directives.lines.push(link_lib);
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.archive_name); }
        for (o of _.object_files.items) unsafe { alloc.free(o); }
        _.object_files.deinit();
        _.link_directives.deinit(alloc);
    }

    pub fn objectCount(): usize {
        return _.object_files.items.len;
    }
}

/// Parses a batch of `KEY=VALUE` environment strings and extracts all `DEP_*_CXXBRIDGE_DIR` entries.
pub fn collectDepsFromEnvLines(alloc: std.mem.Allocator, env_lines: []const []const u8): !DependencyHeaders {
    let deps = DependencyHeaders.init();
    errdefer deps.deinit(alloc);
    for (line of env_lines) {
        if (eq := std.mem.indexOfScalar(u8, line, '=')) {
            const k = line[0..eq];
            const v = line[eq + 1 ..];
            * = try deps.addFromEnvPair(alloc, k, v);
        }
    }
    return deps;
}
