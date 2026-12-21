// Common wire types, JSON serialization helpers, and OpenAPI metadata descriptors
// for `bollard-stubs` (Docker Engine API v1.41).

const std = @import("std");

pub const DOCKER_API_STUB_VERSION: []const u8 = "1.41.0";

pub struct KeyValue {
    pub key: []const u8;
    pub value: []const u8;

    pub static fn init(k: []const u8, v: []const u8): KeyValue {
        return KeyValue{ .key = k, .value = v };
    }
}

pub struct FieldDescriptor {
    pub field_name: []const u8;
    pub json_name: []const u8;
    pub type_name: []const u8;
}

pub struct JsonBuffer {
    pub buf: std.ArrayList(u8);
    pub needs_comma: bool;

    pub static fn init(): JsonBuffer {
        return JsonBuffer{
            .buf = std.ArrayList(u8).empty,
            .needs_comma = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn beginObject(*_, alloc: std.mem.Allocator): !void {
        try _.buf.append(alloc, '{');
        _.needs_comma = false;
    }

    pub fn endObject(*_, alloc: std.mem.Allocator): !void {
        try _.buf.append(alloc, '}');
    }

    pub fn writeKey(*_, alloc: std.mem.Allocator, key: []const u8): !void {
        if (_.needs_comma) {
            try _.buf.append(alloc, ',');
        }
        try _.writeEscapedString(alloc, key);
        try _.buf.append(alloc, ':');
        _.needs_comma = true;
    }

    pub fn writeEscapedString(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.buf.append(alloc, '"');
        for (c of s) {
            if (c == '"') {
                try _.buf.appendSlice(alloc, "\\\"");
            } else if (c == '\\') {
                try _.buf.appendSlice(alloc, "\\\\");
            } else if (c == '\n') {
                try _.buf.appendSlice(alloc, "\\n");
            } else if (c == '\r') {
                try _.buf.appendSlice(alloc, "\\r");
            } else if (c == '\t') {
                try _.buf.appendSlice(alloc, "\\t");
            } else {
                try _.buf.append(alloc, c);
            }
        }
        try _.buf.append(alloc, '"');
    }

    pub fn writeStringField(*_, alloc: std.mem.Allocator, key: []const u8, val: ([]const u8)?): !void {
        if (v := val) {
            try _.writeKey(alloc, key);
            try _.writeEscapedString(alloc, v);
        }
    }

    pub fn writeIntField(*_, alloc: std.mem.Allocator, key: []const u8, val: i64?): !void {
        if (v := val) {
            try _.writeKey(alloc, key);
            const s = try std.fmt.allocPrint(alloc, "{d}", .{v});
            defer { unsafe { alloc.free(s); } }
            try _.buf.appendSlice(alloc, s);
        }
    }

    pub fn writeBoolField(*_, alloc: std.mem.Allocator, key: []const u8, val: bool?): !void {
        if (v := val) {
            try _.writeKey(alloc, key);
            try _.buf.appendSlice(alloc, if (v) "true" else "false");
        }
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.buf.toOwnedSlice(alloc);
    }
}
