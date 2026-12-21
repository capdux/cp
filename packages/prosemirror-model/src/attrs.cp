import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");

pub err ModelError {
    OutOfMemory,
    InvalidRange,
    InvalidContent,
    InvalidSchema,
    InvalidSyntax,
    ReplaceError,
    UnknownNodeType,
    UnknownMarkType,
    InvalidJson,
    InvalidDom,
    NotFound,
}

pub enum AttrKind {
    Null,
    Bool,
    Int,
    Float,
    String,
}

pub struct AttrValue {
    pub kind: AttrKind = AttrKind.Null,
    pub bool_val: bool = false,
    pub int_val: i64 = 0,
    pub float_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub owns_str: bool = false,

    pub static fn initNull(): AttrValue {
        return AttrValue{ kind: AttrKind.Null };
    }

    pub static fn initBool(v: bool): AttrValue {
        return AttrValue{ kind: AttrKind.Bool, bool_val: v };
    }

    pub static fn initInt(v: i64): AttrValue {
        return AttrValue{ kind: AttrKind.Int, int_val: v };
    }

    pub static fn initFloat(v: f64): AttrValue {
        return AttrValue{ kind: AttrKind.Float, float_val: v };
    }

    pub static fn initString(allocator: std.mem.Allocator, s: []const u8): !AttrValue {
        const dup = try unsafe { allocator.dupe(u8, s) };
        return AttrValue{
            kind: AttrKind.String,
            str_val: dup,
            owns_str: true,
        };
    }

    pub static fn initStaticString(s: []const u8): AttrValue {
        return AttrValue{
            kind: AttrKind.String,
            str_val: s,
            owns_str: false,
        };
    }

    pub fn clone(allocator: std.mem.Allocator): !AttrValue {
        switch (_.kind) {
            .String => {
                return try AttrValue.initString(allocator, _.str_val);
            }
            else => {
                return AttrValue{
                    kind: _.kind,
                    bool_val: _.bool_val,
                    int_val: _.int_val,
                    float_val: _.float_val,
                    str_val: _.str_val,
                    owns_str: false,
                };
            }
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == AttrKind.String && _.owns_str && _.str_val.len > 0) {
            unsafe { allocator.free(_.str_val); }
        }
        _.str_val = "";
        _.owns_str = false;
        _.kind = AttrKind.Null;
    }

    pub fn eq(other: AttrValue): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Null => { return true; }
            .Bool => { return _.bool_val == other.bool_val; }
            .Int => { return _.int_val == other.int_val; }
            .Float => { return _.float_val == other.float_val; }
            .String => { return std.mem.eql(u8, _.str_val, other.str_val); }
        }
    }

    pub fn isNull(): bool {
        return _.kind == AttrKind.Null;
    }

    pub fn asInt(): i64? {
        if (_.kind == AttrKind.Int) return _.int_val;
        if (_.kind == AttrKind.Float) return @as(i64, @intFromFloat(_.float_val));
        return null;
    }

    pub fn asString(): ([]const u8)? {
        if (_.kind == AttrKind.String) return _.str_val;
        return null;
    }

    pub fn asBool(): bool? {
        if (_.kind == AttrKind.Bool) return _.bool_val;
        return null;
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            .Null => {
                try out.appendSlice(allocator, "null");
            }
            .Bool => {
                try out.appendSlice(allocator, if (_.bool_val) "true" else "false");
            }
            .Int => {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{_.int_val});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            }
            .Float => {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{_.float_val});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            }
            .String => {
                try writeJsonString(allocator, out, _.str_val);
            }
        }
    }
}

pub fn writeJsonString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (c of s) {
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
}

pub struct AttrEntry {
    pub key: []u8 = "",
    pub value: AttrValue = AttrValue.initNull(),
}

pub struct Attrs {
    pub entries: std.ArrayList(AttrEntry) = std.ArrayList(AttrEntry).empty,

    pub static fn init(): Attrs {
        return Attrs{ entries: std.ArrayList(AttrEntry).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (_.entries.items[idx].key.len > 0) {
                unsafe { allocator.free(_.entries.items[idx].key); }
            }
            _.entries.items[idx].value.deinit(allocator);
        }
        _.entries.deinit(allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn get(key: []const u8): AttrValue? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                return entry.value;
            }
        }
        return null;
    }

    pub fn getInt(key: []const u8, fallback: i64): i64 {
        if (v := _.get(key)) {
            if (iv := v.asInt()) return iv;
        }
        return fallback;
    }

    pub fn getString(key: []const u8): ([]const u8)? {
        if (v := _.get(key)) {
            return v.asString();
        }
        return null;
    }

    pub fn getBool(key: []const u8, fallback: bool): bool {
        if (v := _.get(key)) {
            if (bv := v.asBool()) return bv;
        }
        return fallback;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: AttrValue): !void {
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.entries.items[idx].key, key)) {
                _.entries.items[idx].value.deinit(allocator);
                _.entries.items[idx].value = try value.clone(allocator);
                return;
            }
        }
        const kdup = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(kdup); } }
        const vdup = try value.clone(allocator);
        try _.entries.append(allocator, AttrEntry{ key: kdup, value: vdup });
    }

    pub fn setInt(*_, allocator: std.mem.Allocator, key: []const u8, v: i64): !void {
        try _.set(allocator, key, AttrValue.initInt(v));
    }

    pub fn setBool(*_, allocator: std.mem.Allocator, key: []const u8, v: bool): !void {
        try _.set(allocator, key, AttrValue.initBool(v));
    }

    pub fn setString(*_, allocator: std.mem.Allocator, key: []const u8, v: []const u8): !void {
        try _.set(allocator, key, AttrValue.initStaticString(v));
    }

    pub fn setNull(*_, allocator: std.mem.Allocator, key: []const u8): !void {
        try _.set(allocator, key, AttrValue.initNull());
    }

    pub fn remove(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, _.entries.items[idx].key, key)) {
                unsafe { allocator.free(_.entries.items[idx].key); }
                _.entries.items[idx].value.deinit(allocator);
                * = _.entries.orderedRemove(idx);
                return true;
            }
        }
        return false;
    }

    pub fn clone(allocator: std.mem.Allocator): !Attrs {
        let out = Attrs.init();
        errdefer out.deinit(allocator);
        for (entry of _.entries.items) {
            try out.set(allocator, entry.key, entry.value);
        }
        return out;
    }

    pub fn eq(other: Attrs): bool {
        return compareDeep(_, other);
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.append(allocator, '{');
        for (i of 0.._.entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (idx > 0) try out.append(allocator, ',');
            try writeJsonString(allocator, out, _.entries.items[idx].key);
            try out.append(allocator, ':');
            try _.entries.items[idx].value.writeJson(allocator, out);
        }
        try out.append(allocator, '}');
    }
}

pub fn compareDeep(a: Attrs, b: Attrs): bool {
    if (a.entries.items.len != b.entries.items.len) return false;
    for (entry of a.entries.items) {
        const bv = b.get(entry.key) orelse return false;
        if (!entry.value.eq(bv)) return false;
    }
    return true;
}

pub fn compareStringsIgnoreCase(a: []const u8, b: []const u8): bool {
    return eqIgnoreCase(a, b);
}
