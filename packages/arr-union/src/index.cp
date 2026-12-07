// Source: npm/arr-union@3.1.0 (https://github.com/jonschlinkert/arr-union, MIT) | Upstream LOC: 29 -> CP LOC: 29 (100.0%)
const std = @import("std");
import { strEq } from "cap:ascii";
pub fn contains(comptime T: type, items: []const T, needle: T): bool {
    for (i of 0..items.len) {
        if (items[i] == needle) return true;
    }
    return false;
}
pub fn containsString(items: []const []const u8, needle: []const u8): bool {
    for (i of 0..items.len) {
        if (strEq(items[i], needle)) return true;
    }
    return false;
}
pub fn arrUnionInto(comptime T: type, alloc: std.mem.Allocator, init: *std.ArrayListUnmanaged(T), arrays: []const []const T): !void {
    for (i of 0..arrays.len) {
        for (j of 0..arrays[i].len) {
            if (!contains(T, init.items, arrays[i][j])) try init.append(alloc, arrays[i][j]);
        }
    }
}
pub fn arrUnion(comptime T: type, alloc: std.mem.Allocator, arrays: []const []const T): ![]T {
    let out: std.ArrayListUnmanaged(T) = .empty; errdefer out.deinit(alloc);
    try arrUnionInto(T, alloc, &out, arrays); return out.toOwnedSlice(alloc); }
pub fn arrUnionStrings(alloc: std.mem.Allocator, arrays: []const []const []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty; errdefer out.deinit(alloc);
    for (i of 0..arrays.len) { for (j of 0..arrays[i].len) { if (!containsString(out.items, arrays[i][j])) try out.append(alloc, arrays[i][j]); } }
    return out.toOwnedSlice(alloc); }
