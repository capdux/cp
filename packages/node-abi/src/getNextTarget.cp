const std = @import("std");
import { inc, parseSemver } from "../../semver/src/index.cp";

pub struct AbiTarget {
    pub runtime: []const u8,
    pub target: []const u8,
    pub abi: []const u8,
    pub lts: bool = false,
}

pub fn getNextTarget(allocator: std.mem.Allocator, runtime: []const u8, targets: []const AbiTarget): !([]u8) {
    let latest: ([]const u8)? = null;
    for (t of targets) {
        if (std.mem.eql(u8, t.runtime, runtime)) {
            latest = t.target;
        }
    }
    const latest_target = latest orelse return error.TargetNotFound;
    const is_electron = std.mem.eql(u8, runtime, "electron");
    const increment: []const u8 = if (is_electron) "minor" else "major";

    let buf1: [64]u8 = undefined;
    const n1 = inc(latest_target, increment, &buf1);
    if (n1 == 0) return error.InvalidSemver;
    let next_slice: []const u8 = buf1[0..n1];

    let buf2: [64]u8 = undefined;
    const parsed = parseSemver(latest_target);
    if (is_electron && parsed.valid && parsed.pre_len > 0) {
        const n2 = inc(next_slice, "major", &buf2);
        if (n2 == 0) return error.InvalidSemver;
        next_slice = buf2[0..n2];
    }
    return try unsafe { allocator.dupe(u8, next_slice) };
}
