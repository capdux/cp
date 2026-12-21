import { trim } from "cap:ascii";
import { Jake } from "./jake.cp";
import { TaskActionFn, TaskContext } from "./task.cp";
import { JAKE_VERSION } from "./program.cp";
import { PackageTask } from "./package_task.cp";
import { Semver } from "./publish_engine.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct EnvPair {
    pub key: []const u8 = "",
    pub value: []const u8 = "",
}

/// Expand `${KEY}` and `$KEY` environment placeholders in a command or path template.
pub fn expandEnvTemplate(allocator: std.mem.Allocator, tmpl: []const u8, env: []const EnvPair): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < tmpl.len) {
        if (tmpl[i] == '$' && i + 1 < tmpl.len) {
            if (tmpl[i + 1] == '{') {
                if (close := std.mem.indexOfScalarPos(u8, tmpl, i + 2, '}')) {
                    const key = tmpl[i + 2 .. close];
                    if (val := lookupEnv(env, key)) {
                        try out.appendSlice(val);
                    }
                    i = close + 1;
                    continue;
                }
            } else if (isIdentStart(tmpl[i + 1])) {
                let end = i + 2;
                while (end < tmpl.len && isIdentChar(tmpl[end])) end += 1;
                const key = tmpl[i + 1 .. end];
                if (val := lookupEnv(env, key)) {
                    try out.appendSlice(val);
                }
                i = end;
                continue;
            }
        }
        try out.appendByte(tmpl[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn lookupEnv(env: []const EnvPair, key: []const u8): ([]const u8)? {
    for (p of env) {
        if (std.mem.eql(u8, p.key, key)) return p.value;
    }
    return null;
}

fn isIdentStart(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

fn isIdentChar(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

/// Register standard `package`, `repackage`, `clobberPackage` lifecycle tasks on `jake`
/// for a `PackageTask` (matching upstream `PackageTask.define()`).
pub fn registerPackageTasks(
    jake: *Jake,
    allocator: std.mem.Allocator,
    pkg_name: []const u8,
    pkg_version: []const u8,
    stage_action: TaskActionFn?,
    clean_action: TaskActionFn?,
): !void {
    const empty_p: [0][]const u8 = [];
    const clobber_desc = try std.fmt.allocPrint(allocator, "Remove package products for {s}-{s}", .{ pkg_name, pkg_version });
    defer { unsafe { allocator.free(clobber_desc); } }
    try jake.desc(allocator, clobber_desc);
    * = try jake.task(allocator, "clobberPackage", &empty_p, clean_action);

    const pkg_desc = try std.fmt.allocPrint(allocator, "Build package {s}-{s}", .{ pkg_name, pkg_version });
    defer { unsafe { allocator.free(pkg_desc); } }
    try jake.desc(allocator, pkg_desc);
    * = try jake.task(allocator, "package", &empty_p, stage_action);

    const repkg_prereqs: [2][]const u8 = ["clobberPackage", "package"];
    try jake.desc(allocator, "Force a rebuild of the package files");
    * = try jake.task(allocator, "repackage", &repkg_prereqs, null);
}

/// Register standard `clean` and `clobber` tasks on `jake`.
pub fn registerCleanTasks(
    jake: *Jake,
    allocator: std.mem.Allocator,
    clean_action: TaskActionFn?,
    clobber_action: TaskActionFn?,
): !void {
    const empty_p: [0][]const u8 = [];
    try jake.desc(allocator, "Remove temporary build artifacts");
    * = try jake.task(allocator, "clean", &empty_p, clean_action);

    const clobber_prereqs: [1][]const u8 = ["clean"];
    try jake.desc(allocator, "Remove all generated build and package products");
    * = try jake.task(allocator, "clobber", &clobber_prereqs, clobber_action);
}

/// Check CLI vs local Jake version mismatch (matching `bin/cli.js` `warnOnVersionMismatch`).
pub fn checkVersionMismatch(allocator: std.mem.Allocator, local_version: []const u8): !([]u8)? {
    if (local_version.len == 0 || std.mem.eql(u8, local_version, JAKE_VERSION)) return null;
    const local_sv = Semver.parse(local_version) catch return null;
    const cli_sv = Semver.parse(JAKE_VERSION) catch return null;
    if (local_sv.compare(cli_sv) != 0) {
        return try std.fmt.allocPrint(
            allocator,
            "Warning: Global jake ({s}) differs from local jake ({s})",
            .{ JAKE_VERSION, local_version },
        );
    }
    return null;
}

pub struct TaskMetadata {
    pub name: []u8 = "",
    pub description: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.description.len > 0) unsafe { allocator.free(_.description); }
    }
}

/// Scan a Jakefile source text for `desc("...")` / `task("...")` declarations to list tasks statically.
pub fn scanJakefileDeclarations(allocator: std.mem.Allocator, source: []const u8): ![]TaskMetadata {
    let out = std.ArrayList(TaskMetadata).empty;
    errdefer {
        for (i of 0..out.items.len) out.items[@as(usize, @intCast(i))].deinit(allocator);
        out.deinit(allocator);
    }
    let pending_desc: []const u8 = "";
    let it = std.mem.splitScalar(u8, source, '\n');
    while (line := it.next()) {
        const t = trim(line);
        if (std.mem.startsWith(u8, t, "desc(")) {
            if (q := extractFirstQuoted(t[5..])) {
                pending_desc = q;
            }
        } else if (std.mem.startsWith(u8, t, "task(")) {
            if (q := extractFirstQuoted(t[5..])) {
                try out.append(allocator, TaskMetadata{
                    name: try unsafe { allocator.dupe(u8, q) },
                    description: try unsafe { allocator.dupe(u8, pending_desc) },
                });
                pending_desc = "";
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn extractFirstQuoted(s: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < s.len && s[i] != '\'' && s[i] != '"') i += 1;
    if (i >= s.len) return null;
    const quote = s[i];
    i += 1;
    const start = i;
    while (i < s.len && s[i] != quote) i += 1;
    if (i >= s.len) return null;
    return s[start..i];
}
