// Source: npm/temp-dir@3.0.0 (https://github.com/sindresorhus/temp-dir, MIT) | Upstream LOC: 28 -> CP LOC: 26 (92.9%)
const std = @import("std");
import { osTmpdir as upstreamOsTmpdir } from "../../os-tmpdir/src/index.cp";

extern fn realpath(path: [*:0]const u8, resolved_path: ([*]u8)?): ([*:0]u8)?;
extern fn free(ptr: (*anyopaque)?);

pub fn osTmpdir(allocator: std.mem.Allocator): ![]u8 {
    return upstreamOsTmpdir(allocator);
}

pub fn resolveRealpath(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    const path_z = try allocator.dupeSentinel(u8, path, 0);
    defer { unsafe { allocator.free(path_z); } }
    if (resolved := realpath(path_z.ptr, null)) {
        defer unsafe { free(@ptrCast(resolved)); }
        return try unsafe { allocator.dupe(u8, std.mem.span(resolved)) };
    }
    return try unsafe { allocator.dupe(u8, path) };
}

pub fn temporaryDirectory(allocator: std.mem.Allocator): ![]u8 {
    const raw = try osTmpdir(allocator);
    defer { unsafe { allocator.free(raw); } }
    return try resolveRealpath(allocator, raw);
}
