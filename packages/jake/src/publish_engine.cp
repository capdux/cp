import { trim } from "cap:ascii";
import { JakeError } from "./logger.cp";
import { SemverBump, bumpSemverVersion } from "./package_task.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub struct Semver {
    pub major: u64 = 0,
    pub minor: u64 = 0,
    pub patch: u64 = 0,

    pub static fn parse(raw: []const u8): !Semver {
        let s = trim(raw);
        if (s.len > 0 && (s[0] == 'v' || s[0] == 'V')) s = s[1..];
        if (dash := std.mem.indexOfScalar(u8, s, '-')) s = s[0..dash];
        let parts: [3]u64 = [0, 0, 0];
        let idx: usize = 0;
        let it = std.mem.splitScalar(u8, s, '.');
        while (seg := it.next()) {
            if (idx >= 3) break;
            parts[idx] = std.fmt.parseInt(u64, seg, 10) catch return JakeError.InvalidVersion;
            idx += 1;
        }
        if (idx < 3) return JakeError.InvalidVersion;
        return Semver{ major: parts[0], minor: parts[1], patch: parts[2] };
    }

    pub fn compare(other: Semver): i32 {
        if (_.major != other.major) return if (_.major < other.major) -1 else 1;
        if (_.minor != other.minor) return if (_.minor < other.minor) -1 else 1;
        if (_.patch != other.patch) return if (_.patch < other.patch) -1 else 1;
        return 0;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}", .{ _.major, _.minor, _.patch });
    }
}

/// Extract `"version": "x.y.z"` from a `package.json` string.
pub fn parsePackageJsonVersion(allocator: std.mem.Allocator, pkg_json: []const u8): ![]u8 {
    const key = "\"version\"";
    const kpos = std.mem.indexOf(u8, pkg_json, key) orelse return JakeError.InvalidVersion;
    let i = kpos + key.len;
    while (i < pkg_json.len && pkg_json[i] != ':') i += 1;
    if (i >= pkg_json.len) return JakeError.InvalidVersion;
    i += 1;
    while (i < pkg_json.len && (pkg_json[i] == ' ' || pkg_json[i] == '\t' || pkg_json[i] == '\n')) i += 1;
    if (i >= pkg_json.len || pkg_json[i] != '"') return JakeError.InvalidVersion;
    i += 1;
    const start = i;
    while (i < pkg_json.len && pkg_json[i] != '"') i += 1;
    if (i >= pkg_json.len) return JakeError.InvalidVersion;
    return try unsafe { allocator.dupe(u8, pkg_json[start..i]) };
}

/// Rewrite `"version": "<old>"` to `"version": "<new>"` in a `package.json` string, preserving formatting.
pub fn updatePackageJsonVersion(allocator: std.mem.Allocator, pkg_json: []const u8, new_version: []const u8): ![]u8 {
    const key = "\"version\"";
    const kpos = std.mem.indexOf(u8, pkg_json, key) orelse return JakeError.InvalidVersion;
    let i = kpos + key.len;
    while (i < pkg_json.len && pkg_json[i] != ':') i += 1;
    if (i >= pkg_json.len) return JakeError.InvalidVersion;
    i += 1;
    while (i < pkg_json.len && (pkg_json[i] == ' ' || pkg_json[i] == '\t' || pkg_json[i] == '\n')) i += 1;
    if (i >= pkg_json.len || pkg_json[i] != '"') return JakeError.InvalidVersion;
    const val_start = i + 1;
    let val_end = val_start;
    while (val_end < pkg_json.len && pkg_json[val_end] != '"') val_end += 1;
    if (val_end >= pkg_json.len) return JakeError.InvalidVersion;

    let out = OwnedBytes.init(allocator);
    try out.appendSlice(pkg_json[0..val_start]);
    try out.appendSlice(new_version);
    try out.appendSlice(pkg_json[val_end..]);
    return try out.toOwnedSlice();
}

pub struct GitStatusSummary {
    pub clean: bool = true,
    pub modified_count: usize = 0,
    pub untracked_count: usize = 0,
    pub staged_count: usize = 0,
}

/// Parse `git status --porcelain` output to verify clean working tree before publishing.
pub fn parseGitStatusPorcelain(output: []const u8): GitStatusSummary {
    let summary = GitStatusSummary{ clean: true };
    let it = std.mem.splitScalar(u8, output, '\n');
    while (line := it.next()) {
        if (line.len < 2) continue;
        summary.clean = false;
        const x = line[0];
        const y = line[1];
        if (x == '?' && y == '?') {
            summary.untracked_count += 1;
        } else {
            if (x != ' ' && x != '?') summary.staged_count += 1;
            if (y != ' ' && y != '?') summary.modified_count += 1;
        }
    }
    return summary;
}

pub struct PublishPlanStep {
    pub label: []u8 = "",
    pub command: []u8 = "",
}

pub struct PublishPlan {
    pub package_name: []u8 = "",
    pub old_version: []u8 = "",
    pub new_version: []u8 = "",
    pub branch: []u8 = "",
    pub steps: ManagedVec<PublishPlanStep> = ManagedVec<PublishPlanStep>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.package_name.len > 0) unsafe { allocator.free(_.package_name); }
        if (_.old_version.len > 0) unsafe { allocator.free(_.old_version); }
        if (_.new_version.len > 0) unsafe { allocator.free(_.new_version); }
        if (_.branch.len > 0) unsafe { allocator.free(_.branch); }
        for (s of _.steps.items) {
            unsafe { allocator.free(s.label); }
            unsafe { allocator.free(s.command); }
        }
        _.steps.deinit();
    }

    pub fn stepCount(): usize {
        return _.steps.items.len;
    }
}

/// Build the full Jake PublishTask command pipeline (bump -> commit -> tag -> push -> pack -> npm publish).
pub fn buildPublishPlan(
    allocator: std.mem.Allocator,
    package_name: []const u8,
    current_version: []const u8,
    bump: SemverBump,
    branch: []const u8,
    git_cmd: []const u8,
    npm_cmd: []const u8,
): !PublishPlan {
    const next_ver = try bumpSemverVersion(allocator, current_version, bump);
    errdefer { unsafe { allocator.free(next_ver); } }
    const br = if (branch.len > 0) branch else "main";
    const g = if (git_cmd.len > 0) git_cmd else "git";
    const n = if (npm_cmd.len > 0) npm_cmd else "npm";

    let plan = PublishPlan{
        package_name: try unsafe { allocator.dupe(u8, package_name) },
        old_version: try unsafe { allocator.dupe(u8, current_version) },
        new_version: next_ver,
        branch: try unsafe { allocator.dupe(u8, br) },
        steps: ManagedVec<PublishPlanStep>.init(allocator),
    };
    errdefer plan.deinit(allocator);

    try appendPlanStep(allocator, &plan, "commit", try std.fmt.allocPrint(allocator, "{s} commit -am \"Version {s}\"", .{ g, next_ver }));
    try appendPlanStep(allocator, &plan, "tag", try std.fmt.allocPrint(allocator, "{s} tag -a v{s} -m \"Version {s}\"", .{ g, next_ver, next_ver }));
    try appendPlanStep(allocator, &plan, "push", try std.fmt.allocPrint(allocator, "{s} push origin {s} --tags", .{ g, br }));
    try appendPlanStep(allocator, &plan, "publish", try std.fmt.allocPrint(allocator, "{s} publish pkg/{s}-{s}.tar.gz", .{ n, package_name, next_ver }));
    return plan;
}

fn appendPlanStep(allocator: std.mem.Allocator, plan: *PublishPlan, label: []const u8, cmd_owned: []u8): !void {
    errdefer { unsafe { allocator.free(cmd_owned); } }
    const ldup = try unsafe { allocator.dupe(u8, label) };
    errdefer { unsafe { allocator.free(ldup); } }
    try plan.steps.push(PublishPlanStep{ label: ldup, command: cmd_owned });
}
