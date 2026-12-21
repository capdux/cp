// Source: npm/find-root@1.1.0 (https://github.com/js-n/find-root, MIT) | Upstream LOC: 31 -> CP LOC: 36 (116.1%)
const std = @import("std");
import { exists } from "cap:fs";

pub const FindRootError = error { NotFound, OutOfMemory };
pub type CheckFn = *const fn ([]const u8): bool;

pub fn defaultCheck(dir: []const u8): bool {
    let buf: [4096]u8 = undefined;
    const sep: []const u8 = if (dir.len > 0 && dir[dir.len - 1] == '/') "" else "/";
    const full = std.fmt.bufPrint(&buf, "{s}{s}package.json", .{ dir, sep }) catch return false;
    return exists(full);
}
pub fn findRoot(alloc: std.mem.Allocator, start: []const u8): ([]u8) ! FindRootError {
    return findRootWithCheck(alloc, start, defaultCheck);
}

pub fn findRootWithCheck(alloc: std.mem.Allocator, start: []const u8, check: CheckFn): ([]u8) ! FindRootError {
    if (start.len == 0) return FindRootError.NotFound;
    let end: usize = start.len;
    while (end > 1 && start[end - 1] == '/') {
        end -= 1;
    }
    while (true) {
        const dir = start[0..end];
        if (check(dir)) {
            return try unsafe { alloc.dupe(u8, dir) };
        }
        if (end == 0 || (end == 1 && start[0] == '/')) {
            return FindRootError.NotFound;
        }
        const slash = std.mem.lastIndexOfScalar(u8, start[0..end], '/');
        if (slash == null) return FindRootError.NotFound;
        end = if (slash.? == 0) 1 else slash.?;
    }
}
