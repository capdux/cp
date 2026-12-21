import { strEq } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const DEFAULT_MAX_DEPTH: usize = 1000;
pub const DEFAULT_MAX_PACKED_LENGTH: usize = 64 * 1024 * 1024;

pub enum TokenName {
    startObject,
    endObject,
    startArray,
    endArray,
    startKey,
    endKey,
    keyValue,
    startString,
    endString,
    stringChunk,
    stringValue,
    startNumber,
    endNumber,
    numberChunk,
    numberValue,
    nullValue,
    trueValue,
    falseValue,
    comment,
}

pub struct Token {
    pub name: TokenName,
    pub value: []const u8 = "",
    pub line: usize = 1,
    pub offset: usize = 0,

    pub static fn simple(name: TokenName): Token {
        return Token{ .name = name };
    }

    pub static fn withValue(name: TokenName, val: []const u8): Token {
        return Token{ .name = name, .value = val };
    }

    pub fn isValueStart(): bool {
        return switch (_.name) {
            .startObject, .startArray, .startString, .startNumber,
            .nullValue, .trueValue, .falseValue, .stringValue, .numberValue => true,
            else => false,
        };
    }

    pub fn isContainerStart(): bool {
        return _.name == TokenName.startObject or _.name == TokenName.startArray;
    }

    pub fn isContainerEnd(): bool {
        return _.name == TokenName.endObject or _.name == TokenName.endArray;
    }

    pub fn isCheckable(): bool {
        return switch (_.name) {
            .startObject, .startArray, .startString, .startNumber,
            .nullValue, .trueValue, .falseValue, .stringValue, .numberValue => true,
            else => false,
        };
    }

    pub fn matchingStopToken(): TokenName? {
        return switch (_.name) {
            .startObject => TokenName.endObject,
            .startArray => TokenName.endArray,
            .startString => TokenName.endString,
            .startNumber => TokenName.endNumber,
            .startKey => TokenName.endKey,
            else => null,
        };
    }

    pub fn equal(other: Token): bool {
        return _.name == other.name and strEq(_.value, other.value);
    }
}

pub enum ValueKind {
    null_val,
    bool_val,
    num_val,
    str_val,
    array_val,
    object_val,
}

pub struct ObjectField {
    pub key: []const u8,
    pub value: StreamValue,
}

pub struct StreamValue {
    pub kind: ValueKind = ValueKind.null_val,
    pub bool_v: bool = false,
    pub num_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub arr_v: []const StreamValue = &.{},
    pub obj_v: []const ObjectField = &.{},

    pub static fn nullVal(): StreamValue {
        return StreamValue{ .kind = ValueKind.null_val };
    }

    pub static fn boolean(b: bool): StreamValue {
        return StreamValue{ .kind = ValueKind.bool_val, .bool_v = b };
    }

    pub static fn number(n: f64): StreamValue {
        return StreamValue{ .kind = ValueKind.num_val, .num_v = n };
    }

    pub static fn str(s: []const u8): StreamValue {
        return StreamValue{ .kind = ValueKind.str_val, .str_v = s };
    }

    pub static fn arr(items: []const StreamValue): StreamValue {
        return StreamValue{ .kind = ValueKind.array_val, .arr_v = items };
    }

    pub static fn obj(fields: []const ObjectField): StreamValue {
        return StreamValue{ .kind = ValueKind.object_val, .obj_v = fields };
    }

    pub fn get(key: []const u8): StreamValue? {
        if (_.kind != ValueKind.object_val) return null;
        for (f of _.obj_v) {
            if (strEq(f.key, key)) return f.value;
        }
        return null;
    }

    pub fn at(idx: usize): StreamValue? {
        if (_.kind != ValueKind.array_val or idx >= _.arr_v.len) return null;
        return _.arr_v[idx];
    }

    pub fn equal(other: StreamValue): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .null_val => true,
            .bool_val => _.bool_v == other.bool_v,
            .num_val => _.num_v == other.num_v,
            .str_val => strEq(_.str_v, other.str_v),
            .array_val => blk: {
                if (_.arr_v.len != other.arr_v.len) break :blk false;
                for (i of 0.._.arr_v.len) {
                    const ui: usize = @intCast(i);
                    if (!_.arr_v[ui].equal(other.arr_v[ui])) break :blk false;
                }
                break :blk true;
            },
            .object_val => blk: {
                if (_.obj_v.len != other.obj_v.len) break :blk false;
                for (f of _.obj_v) {
                    const ov = other.get(f.key) orelse break :blk false;
                    if (!f.value.equal(ov)) break :blk false;
                }
                break :blk true;
            },
        };
    }
}

pub enum PathPartKind {
    key_part,
    index_part,
}

pub struct PathPart {
    pub kind: PathPartKind,
    pub key: []const u8 = "",
    pub index: usize = 0,

    pub static fn fromKey(k: []const u8): PathPart {
        return PathPart{ .kind = PathPartKind.key_part, .key = k };
    }

    pub static fn fromIndex(idx: usize): PathPart {
        return PathPart{ .kind = PathPartKind.index_part, .index = idx };
    }
}

pub struct PathStack {
    pub parts: std.ArrayList(PathPart),

    pub static fn init(): PathStack {
        return PathStack{ .parts = .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parts.deinit(alloc);
    }

    pub fn pushKey(*_, alloc: std.mem.Allocator, key: []const u8): !void {
        try _.parts.append(alloc, PathPart.fromKey(key));
    }

    pub fn pushIndex(*_, alloc: std.mem.Allocator, idx: usize): !void {
        try _.parts.append(alloc, PathPart.fromIndex(idx));
    }

    pub fn pop(*_): PathPart? {
        if (_.parts.items.len == 0) return null;
        return _.parts.pop();
    }

    pub fn depth(): usize {
        return _.parts.items.len;
    }

    pub fn formatPath(alloc: std.mem.Allocator, separator: u8): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (i of 0.._.parts.items.len) {
            const ui: usize = @intCast(i);
            if (ui > 0) try out.appendByte(separator);
            const p = _.parts.items[ui];
            if (p.kind == PathPartKind.key_part) {
                try out.appendSlice(p.key);
            } else {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{p.index});
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(s);
            }
        }
        return out.toOwnedSlice();
    }
}

pub fn writeJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    const hex = "0123456789abcdef";
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0c => try out.appendSlice(alloc, "\\f"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => {
                if (c < 0x20) {
                    try out.appendSlice(alloc, "\\u00");
                    try out.append(alloc, hex[(c >> 4) & 0x0f]);
                    try out.append(alloc, hex[c & 0x0f]);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}
