// Source: npm/array-back@6.2.3 (https://github.com/75lb/array-back, MIT) | Upstream LOC: 58 -> CP LOC: 57 (98.3%)
const std = @import("std");

pub fn ArrayInput(comptime T: type): type {
    return union(enum) {
        none: void,
        single: T,
        many: []const T,
    };
}

pub fn empty(comptime T: type, alloc: std.mem.Allocator): ![]T {
    return unsafe { alloc.alloc(T, 0) };
}

pub fn fromScalar(comptime T: type, alloc: std.mem.Allocator, value: T): ![]T {
    let out = try unsafe { alloc.alloc(T, 1) };
    out[0] = value;
    return out;
}

pub fn fromOptional(comptime T: type, alloc: std.mem.Allocator, input: T?): ![]T {
    if (v := input) {
        return fromScalar(T, alloc, v);
    }
    return empty(T, alloc);
}

pub fn fromSlice(comptime T: type, alloc: std.mem.Allocator, items: []const T): ![]T {
    if (items.len == 0) return empty(T, alloc);
    let out = try unsafe { alloc.alloc(T, items.len) };
    for (i of 0..items.len) {
        out[i] = items[i];
    }
    return out;
}

pub fn fromOptionalSlice(comptime T: type, alloc: std.mem.Allocator, input: ([]const T)?): ![]T {
    if (items := input) {
        return fromSlice(T, alloc, items);
    }
    return empty(T, alloc);
}

pub fn arrayify(comptime T: type, alloc: std.mem.Allocator, input: ArrayInput(T)): ![]T {
    switch (input) {
        .none => {
            return empty(T, alloc);
        }
        .single => |v| {
            return fromScalar(T, alloc, v);
        }
        .many => |items| {
            return fromSlice(T, alloc, items);
        }
    }
}
