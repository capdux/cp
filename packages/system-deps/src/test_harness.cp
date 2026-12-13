// Test harness & fixture builders for system-deps
// Mirrors upstream `src/test.rs` and `src/test_binary.rs` scenario builders,
// `.pc` fixture generators, Cargo.toml scenario templates, and Cargo flag verifiers.

const std = @import("std");
import { Config, ProbeResult } from "./config.cp";
import { Dependencies, Library, InternalLib, Source } from "./library.cp";
import { MetaData, compareVersions, versionSatisfies } from "./metadata.cp";
import { EnvVariable, BuildInternal } from "./env.cp";

pub struct PcFixtureBuilder {
    pub name: []u8;
    pub description: []u8;
    pub version: []u8;
    pub prefix: []u8;
    pub libs: std.ArrayList([]u8);
    pub libs_private: std.ArrayList([]u8);
    pub cflags: std.ArrayList([]u8);
    pub requires: std.ArrayList([]u8);

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, version: []const u8): !PcFixtureBuilder {
        return PcFixtureBuilder{
            .name = try alloc.dupe(u8, name),
            .description = try alloc.dupe(u8, "Synthetic test library"),
            .version = try alloc.dupe(u8, version),
            .prefix = try alloc.dupe(u8, "/usr"),
            .libs = std.ArrayList([]u8).empty,
            .libs_private = std.ArrayList([]u8).empty,
            .cflags = std.ArrayList([]u8).empty,
            .requires = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        alloc.free(_.description);
        alloc.free(_.version);
        alloc.free(_.prefix);
        for (s of _.libs.items) alloc.free(s);
        _.libs.deinit(alloc);
        for (s of _.libs_private.items) alloc.free(s);
        _.libs_private.deinit(alloc);
        for (s of _.cflags.items) alloc.free(s);
        _.cflags.deinit(alloc);
        for (s of _.requires.items) alloc.free(s);
        _.requires.deinit(alloc);
    }

    pub fn setPrefix(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        alloc.free(_.prefix);
        _.prefix = try alloc.dupe(u8, prefix);
    }

    pub fn setDescription(*_, alloc: std.mem.Allocator, desc: []const u8): !void {
        alloc.free(_.description);
        _.description = try alloc.dupe(u8, desc);
    }

    pub fn addLibFlag(*_, alloc: std.mem.Allocator, flag: []const u8): !void {
        try _.libs.append(alloc, try alloc.dupe(u8, flag));
    }

    pub fn addLibPrivateFlag(*_, alloc: std.mem.Allocator, flag: []const u8): !void {
        try _.libs_private.append(alloc, try alloc.dupe(u8, flag));
    }

    pub fn addCflag(*_, alloc: std.mem.Allocator, flag: []const u8): !void {
        try _.cflags.append(alloc, try alloc.dupe(u8, flag));
    }

    pub fn addRequire(*_, alloc: std.mem.Allocator, req: []const u8): !void {
        try _.requires.append(alloc, try alloc.dupe(u8, req));
    }

    pub fn renderAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);

        try appendFmt(alloc, &buf, "prefix={s}\n", .{_.prefix});
        try buf.appendSlice(alloc, "exec_prefix=${prefix}\n");
        try buf.appendSlice(alloc, "libdir=${exec_prefix}/lib\n");
        try buf.appendSlice(alloc, "includedir=${prefix}/include\n\n");
        try appendFmt(alloc, &buf, "Name: {s}\n", .{_.name});
        try appendFmt(alloc, &buf, "Description: {s}\n", .{_.description});
        try appendFmt(alloc, &buf, "Version: {s}\n", .{_.version});

        if (_.requires.items.len > 0) {
            try buf.appendSlice(alloc, "Requires:");
            for (r of _.requires.items) {
                try buf.append(alloc, ' ');
                try buf.appendSlice(alloc, r);
            }
            try buf.append(alloc, '\n');
        }

        try buf.appendSlice(alloc, "Libs: -L${libdir}");
        for (l of _.libs.items) {
            try buf.append(alloc, ' ');
            try buf.appendSlice(alloc, l);
        }
        try buf.append(alloc, '\n');

        if (_.libs_private.items.len > 0) {
            try buf.appendSlice(alloc, "Libs.private:");
            for (lp of _.libs_private.items) {
                try buf.append(alloc, ' ');
                try buf.appendSlice(alloc, lp);
            }
            try buf.append(alloc, '\n');
        }

        try buf.appendSlice(alloc, "Cflags: -I${includedir}");
        for (cf of _.cflags.items) {
            try buf.append(alloc, ' ');
            try buf.appendSlice(alloc, cf);
        }
        try buf.append(alloc, '\n');

        return try buf.toOwnedSlice(alloc);
    }
}

fn appendFmt(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), comptime fmt: []const u8, args: anytype): !void {
    const s = try std.fmt.allocPrint(alloc, fmt, args);
    defer alloc.free(s);
    try buf.appendSlice(alloc, s);
}

pub struct CargoMetadataAssertion {
    pub raw: []const u8;

    pub static fn init(metadata: []const u8): CargoMetadataAssertion {
        return CargoMetadataAssertion{ .raw = metadata };
    }

    pub fn hasLine(expected: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.eql(u8, line, expected)) {
                return true;
            }
        }
        return false;
    }

    pub fn hasLinkLib(lib_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-link-lib=")) {
                const rhs = line["cargo:rustc-link-lib=".len..];
                if (std.mem.eql(u8, rhs, lib_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasStaticLinkLib(lib_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-link-lib=static=")) {
                const rhs = line["cargo:rustc-link-lib=static=".len..];
                if (std.mem.eql(u8, rhs, lib_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasFrameworkLib(fw_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-link-lib=framework=")) {
                const rhs = line["cargo:rustc-link-lib=framework=".len..];
                if (std.mem.eql(u8, rhs, fw_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasCfg(cfg_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-cfg=")) {
                const rhs = line["cargo:rustc-cfg=".len..];
                if (std.mem.eql(u8, rhs, cfg_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasCheckCfg(cfg_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-check-cfg=cfg(")) {
                const rest = line["cargo:rustc-check-cfg=cfg(".len..];
                if (rest.len == cfg_name.len + 1 && rest[rest.len - 1] == ')' && std.mem.eql(u8, rest[0..cfg_name.len], cfg_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasInclude(path: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:include=")) {
                const rhs = line["cargo:include=".len..];
                if (std.mem.eql(u8, rhs, path)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasSearchNative(path: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rustc-link-search=native=")) {
                const rhs = line["cargo:rustc-link-search=native=".len..];
                if (std.mem.eql(u8, rhs, path)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn hasRerunEnv(env_name: []const u8): bool {
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (std.mem.startsWith(u8, line, "cargo:rerun-if-env-changed=")) {
                const rhs = line["cargo:rerun-if-env-changed=".len..];
                if (std.mem.eql(u8, rhs, env_name)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn lineCount(): usize {
        let count: usize = 0;
        let lines = std.mem.splitScalar(u8, _.raw, '\n');
        while (line := lines.next()) {
            if (line.len > 0) {
                count += 1;
            }
        }
        return count;
    }
}

pub struct ScenarioHarness {
    pub cfg: Config;
    pub alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator, target: []const u8): !ScenarioHarness {
        return ScenarioHarness{
            .cfg = try Config.newMock(alloc, target),
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        _.cfg.deinit(_.alloc);
    }

    pub fn withCargoToml(*_, toml: []const u8): !void {
        try _.cfg.setCargoToml(_.alloc, toml);
    }

    pub fn withPc(*_, pkg_name: []const u8, version: []const u8, lib_flag: []const u8): !void {
        let fb = try PcFixtureBuilder.init(_.alloc, pkg_name, version);
        defer fb.deinit(_.alloc);
        try fb.addLibFlag(_.alloc, lib_flag);
        const pc_text = try fb.renderAlloc(_.alloc);
        defer _.alloc.free(pc_text);
        try _.cfg.registerPc(_.alloc, pkg_name, pc_text);
    }

    pub fn withStaticPc(
        *_,
        pkg_name: []const u8,
        version: []const u8,
        lib_flag: []const u8,
        priv_flag: []const u8,
        define_flag: []const u8,
    ): !void {
        let fb = try PcFixtureBuilder.init(_.alloc, pkg_name, version);
        defer fb.deinit(_.alloc);
        try fb.addLibFlag(_.alloc, lib_flag);
        try fb.addLibPrivateFlag(_.alloc, priv_flag);
        try fb.addCflag(_.alloc, define_flag);
        const pc_text = try fb.renderAlloc(_.alloc);
        defer _.alloc.free(pc_text);
        try _.cfg.registerPc(_.alloc, pkg_name, pc_text);
    }

    pub fn runProbe(*_): !ProbeResult {
        return try _.cfg.probeFull(_.alloc);
    }
}

pub struct BinaryCheckSummary {
    pub total_deps: usize;
    pub probed_ok: usize;
    pub skipped_optional: usize;
    pub skipped_cfg: usize;
    pub skipped_feature: usize;
    pub from_pkg_config: usize;
    pub from_env: usize;
    pub from_internal: usize;

    pub static fn fromProbeResult(res: ProbeResult): BinaryCheckSummary {
        let pc_count: usize = 0;
        let env_count: usize = 0;
        let int_count: usize = 0;
        for (rec of res.deps.records.items) {
            switch (rec.lib.source) {
                Source.PkgConfig => pc_count += 1,
                Source.EnvVariables => env_count += 1,
                Source.Internal => int_count += 1,
            }
        }
        return BinaryCheckSummary{
            .total_deps = res.deps.records.items.len + res.skipped_optional.items.len + res.skipped_cfg.items.len + res.skipped_feature.items.len,
            .probed_ok = res.deps.records.items.len,
            .skipped_optional = res.skipped_optional.items.len,
            .skipped_cfg = res.skipped_cfg.items.len,
            .skipped_feature = res.skipped_feature.items.len,
            .from_pkg_config = pc_count,
            .from_env = env_count,
            .from_internal = int_count,
        };
    }
}

/// Convenience helper matching `system_deps::probe()`
pub fn probeWithToml(alloc: std.mem.Allocator, toml: []const u8, target: []const u8): !Dependencies {
    let cfg = try Config.newMock(alloc, target);
    defer cfg.deinit(alloc);
    try cfg.setCargoToml(alloc, toml);
    return try cfg.probe(alloc);
}

/// Validates a Cargo.toml system-deps section without invoking pkg-config
pub fn validateMetadataOnly(alloc: std.mem.Allocator, toml: []const u8): !usize {
    let md = try MetaData.fromStr(alloc, toml);
    defer md.deinit(alloc);
    return md.len();
}

/// Utility to inspect version comparison & satisfaction semantics
pub fn checkVersionRange(actual: []const u8, requirement: []const u8): bool {
    return versionSatisfies(actual, requirement);
}

pub fn compareVersionStrings(a: []const u8, b: []const u8): i32 {
    return compareVersions(a, b);
}

pub fn formatEnvVarNameAlloc(alloc: std.mem.Allocator, lib_name: []const u8, is_lib: bool): ![]u8 {
    const v = if (is_lib) EnvVariable.newLib(lib_name) else EnvVariable.newNoPkgConfig(lib_name);
    return try v.formatNameAlloc(alloc);
}

pub fn parseBuildInternalPolicy(raw: []const u8): !BuildInternal {
    return try BuildInternal.fromStr(raw);
}

pub struct TargetMatrixCase {
    pub triple: []const u8;
    pub expect_count: usize;
    pub expect_skipped_cfg: usize;
}

pub struct TargetMatrixReport {
    pub total_cases: usize;
    pub passed_cases: usize;
    pub failed_cases: usize;

    pub fn allPassed(): bool {
        return _.failed_cases == 0 && _.passed_cases == _.total_cases;
    }
}

/// Evaluates a single Cargo.toml against multiple target triples and verifies expected
/// probed & cfg-skipped dependency counts (mirrors upstream cross-target test matrix).
pub fn runTargetMatrix(
    alloc: std.mem.Allocator,
    toml: []const u8,
    pc_names: []const []const u8,
    pc_versions: []const []const u8,
    cases: []const TargetMatrixCase,
): !TargetMatrixReport {
    let report = TargetMatrixReport{
        .total_cases = cases.len,
        .passed_cases = 0,
        .failed_cases = 0,
    };

    for (c of cases) {
        let h = try ScenarioHarness.init(alloc, c.triple);
        defer h.deinit();
        try h.withCargoToml(toml);

        let idx: usize = 0;
        while (idx < pc_names.len && idx < pc_versions.len) {
            const flag = try std.fmt.allocPrint(alloc, "-l{s}", .{pc_names[idx]});
            defer alloc.free(flag);
            try h.withPc(pc_names[idx], pc_versions[idx], flag);
            idx += 1;
        }

        let res = try h.runProbe();
        defer res.deinit(alloc);

        if (res.deps.len() == c.expect_count && res.skipped_cfg.items.len == c.expect_skipped_cfg) {
            report.passed_cases += 1;
        } else {
            report.failed_cases += 1;
        }
    }

    return report;
}

pub struct DepDiagnosticItem {
    pub dep_key: []u8;
    pub lib_name: []u8;
    pub version: []u8;
    pub source_label: []const u8;
    pub is_static: bool;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.dep_key);
        alloc.free(_.lib_name);
        alloc.free(_.version);
    }
}

pub struct ProbeDiagnosticReport {
    pub items: std.ArrayList(DepDiagnosticItem);

    pub static fn fromDependencies(alloc: std.mem.Allocator, deps: Dependencies): !ProbeDiagnosticReport {
        let out = ProbeDiagnosticReport{
            .items = std.ArrayList(DepDiagnosticItem).empty,
        };
        errdefer out.deinit(alloc);

        for (rec of deps.records.items) {
            try out.items.append(alloc, DepDiagnosticItem{
                .dep_key = try alloc.dupe(u8, rec.key),
                .lib_name = try alloc.dupe(u8, rec.lib.name),
                .version = try alloc.dupe(u8, rec.lib.version),
                .source_label = rec.lib.source.asStr(),
                .is_static = rec.lib.statik,
            });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*it of _.items.items) {
            it.deinit(alloc);
        }
        _.items.deinit(alloc);
    }

    pub fn formatSummaryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        for (it of _.items.items) {
            const mode = if (it.is_static) "static" else "dynamic";
            const line = try std.fmt.allocPrint(
                alloc,
                "{s} -> {s} ({s}) via {s} [{s}]\n",
                .{ it.dep_key, it.lib_name, it.version, it.source_label, mode },
            );
            defer alloc.free(line);
            try buf.appendSlice(alloc, line);
        }
        return try buf.toOwnedSlice(alloc);
    }
}

/// Checks whether a given `SYSTEM_DEPS_*` variable name follows canonical uppercase underscore form.
pub fn isCanonicalSystemDepsEnv(name: []const u8): bool {
    if (!std.mem.startsWith(u8, name, "SYSTEM_DEPS_")) {
        return false;
    }
    for (c of name) {
        const ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}

/// Formats a Cargo `rerun-if-env-changed` directive for a dependency override variable.
pub fn formatRerunDirectiveAlloc(alloc: std.mem.Allocator, env_var: EnvVariable): ![]u8 {
    const name = try env_var.formatNameAlloc(alloc);
    defer alloc.free(name);
    return try std.fmt.allocPrint(alloc, "cargo:rerun-if-env-changed={s}", .{name});
}

