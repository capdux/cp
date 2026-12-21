// Source: npm/common-ancestor-path@2.0.0 (https://github.com/isaacs/common-ancestor-path, BlueOak-1.0.0) | Upstream LOC: 15 -> CP LOC: 18 (120.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { parse, normalize, PathStyle } from "cap:paths";
pub fn commonAncestorPairWithStyle(alloc: std.mem.Allocator, a: []const u8, b: []const u8, style: PathStyle): !([]u8)? {
    if (std.mem.eql(u8, a, b)) return try unsafe { alloc.dupe(u8, a) };
    if (a.len == 0 || b.len == 0 || !std.mem.eql(u8, parse(a, style).root, parse(b, style).root)) return null;
    const sep: u8 = if (style == .Windows) '\\' else '/';
    const na = normalize(alloc, a, style) catch return null; defer unsafe { alloc.free(na); }
    const nb = normalize(alloc, b, style) catch return null; defer unsafe { alloc.free(nb); }
    let ia = std.mem.splitScalar(u8, na, sep); let ib = std.mem.splitScalar(u8, nb, sep);
    let out = OwnedBytes.init(alloc); errdefer out.deinit(); let count: usize = 0;
    while (sa := ia.next()) { const sb = ib.next() ?? break; if (!std.mem.eql(u8, sa, sb)) break; if (count > 0) try out.appendByte(sep); try out.appendSlice(sa); count += 1; }
    return try out.toOwnedSlice();
}
pub fn commonAncestorPathWithStyle(alloc: std.mem.Allocator, paths: []const []const u8, style: PathStyle): !([]u8)? {
    if (paths.len == 0) return null; let cur: []u8 = try unsafe { alloc.dupe(u8, paths[0]) };
    for (i of 1..paths.len) { const next = try commonAncestorPairWithStyle(alloc, cur, paths[i], style); unsafe { alloc.free(cur); } if (n := next) { cur = n; } else { return null; } } return cur;
} pub fn commonAncestorPath(alloc: std.mem.Allocator, paths: []const []const u8): !([]u8)? { return commonAncestorPathWithStyle(alloc, paths, .Posix); }
