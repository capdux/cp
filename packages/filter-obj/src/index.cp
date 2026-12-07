// Source: npm/filter-obj@6.1.0 (https://github.com/sindresorhus/filter-obj, MIT) | Upstream LOC: 47 -> CP LOC: 55 (117.0%)
const std = @import("std");

pub fn Entry(comptime V: type): type {
    return struct { pub key: []const u8, pub value: V, pub enumerable: bool = true };
}
pub const StringEntry = Entry([]const u8);

fn hasKey(keys: []const []const u8, key: []const u8): bool {
    let i: usize = 0;
    while (i < keys.len) { if (std.mem.eql(u8, keys[i], key)) return true; i += 1; }
    return false;
}

pub fn includeKeys(comptime V: type, alloc: std.mem.Allocator, object: []const Entry(V), keys: []const []const u8): ![]Entry(V) {
    let out: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < keys.len) {
        let j: usize = 0;
        while (j < object.len) {
            if (std.mem.eql(u8, object[j].key, keys[i])) {
                if (object[j].enumerable) try out.append(alloc, object[j]);
                break;
            }
            j += 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn excludeKeys(comptime V: type, alloc: std.mem.Allocator, object: []const Entry(V), keys: []const []const u8): ![]Entry(V) {
    let out: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < object.len) {
        if (object[i].enumerable && !hasKey(keys, object[i].key)) try out.append(alloc, object[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

fn filterPred(comptime V: type, alloc: std.mem.Allocator, object: []const Entry(V), pred: *const fn ([]const u8, V) bool, keep: bool): ![]Entry(V) {
    let out: std.ArrayListUnmanaged(Entry(V)) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < object.len) {
        if (object[i].enumerable && pred(object[i].key, object[i].value) == keep) try out.append(alloc, object[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}
pub fn includeKeysByPredicate(comptime V: type, a: std.mem.Allocator, o: []const Entry(V), p: *const fn ([]const u8, V) bool): ![]Entry(V) { return filterPred(V, a, o, p, true); }
pub fn excludeKeysByPredicate(comptime V: type, a: std.mem.Allocator, o: []const Entry(V), p: *const fn ([]const u8, V) bool): ![]Entry(V) { return filterPred(V, a, o, p, false); }
