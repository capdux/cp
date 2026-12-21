// Source: npm/npm-normalize-package-bin@6.0.0 (https://github.com/npm/npm-normalize-package-bin, ISC) | Upstream LOC: 64 -> CP LOC: 73 (114.1%)
// Turn any flavor of allowable package.json `bin` field (string, array, or object) into a sanitized bin map.
const std = @import("std");
import { PosixPath, joinPosix } from "cap:path";

fn replaceAndJoin(allocator: std.mem.Allocator, input: []const u8, replace_colon: bool, use_base: bool): ![]u8 {
    let tmp = try unsafe { allocator.dupe(u8, input) };
    defer { unsafe { allocator.free(tmp); } }
    let i: usize = 0;
    while (i < tmp.len) {
        if (tmp[i] == '\\' or (replace_colon and tmp[i] == ':')) tmp[i] = '/';
        i += 1;
    }
    let buf: [4096]u8 = undefined;
    const parts: [2][]const u8 = .{ "/", if (use_base) PosixPath.basename(tmp, null) else tmp };
    const joined = joinPosix(&parts, &buf);
    return unsafe { allocator.dupe(u8, if (joined.len > 0 and joined[0] == '/') joined[1..] else joined) };
}

/// Sanitize a bin command key: `join('/', basename(binKey.replace(/\\|:/g, '/'))).slice(1)`.
pub fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: []const u8): ![]u8 {
    return replaceAndJoin(allocator, bin_key, true, true);
}

/// Sanitize a bin target path: `join('/', target.replace(/\\/g, '/')).slice(1)`.
pub fn sanitizeBinTarget(allocator: std.mem.Allocator, target: []const u8): ![]u8 {
    return replaceAndJoin(allocator, target, false, false);
}

fn normalizeObject(allocator: std.mem.Allocator, pkg: *std.json.ObjectMap, orig: std.json.ObjectMap): !void {
    let clean: std.json.ObjectMap = .empty;
    let it = orig.iterator();
    while (entry := it.next()) {
        const val = entry.value_ptr.*;
        if (val != .string) continue;
        const base = try sanitizeBinKey(allocator, entry.key_ptr.*);
        if (base.len == 0) { unsafe { allocator.free(base); } continue; }
        const bin_target = try sanitizeBinTarget(allocator, val.string);
        if (bin_target.len == 0) { unsafe { allocator.free(base); } unsafe { allocator.free(bin_target); } continue; }
        try clean.put(allocator, base, std.json.Value{ .string = bin_target });
    }
    if (clean.count() > 0) {
        try pkg.put(allocator, "bin", std.json.Value{ .object = clean });
    } else {
        clean.deinit(allocator);
        * = pkg.orderedRemove("bin");
    }
}

/// Normalize `pkg.bin` (string, array, or object) in-place on a `std.json.ObjectMap`.
pub fn normalize(allocator: std.mem.Allocator, pkg: *std.json.ObjectMap): !void {
    const bin_val = pkg.get("bin") orelse { * = pkg.orderedRemove("bin"); return; };
    switch (bin_val) {
        .string => |s| {
            const name_val = pkg.get("name") orelse { * = pkg.orderedRemove("bin"); return; };
            if (s.len == 0 or name_val != .string or name_val.string.len == 0) { * = pkg.orderedRemove("bin"); return; }
            let orig: std.json.ObjectMap = .empty;
            defer orig.deinit(allocator);
            try orig.put(allocator, name_val.string, std.json.Value{ .string = s });
            try normalizeObject(allocator, pkg, orig);
        },
        .array => |arr| {
            let orig: std.json.ObjectMap = .empty;
            defer orig.deinit(allocator);
            for (item of arr.items) {
                if (item == .string) try orig.put(allocator, PosixPath.basename(item.string, null), item);
            }
            try normalizeObject(allocator, pkg, orig);
        },
        .object => |obj| try normalizeObject(allocator, pkg, obj),
        else => { * = pkg.orderedRemove("bin"); },
    }
}
