// Resolved GraphQL ConstValue representation, equality, cloning, and GraphQL formatting.
// Mirrors crates.io/async-graphql-value ConstValue.
const std = @import("std");
import { Name, Number } from "./name.cp";

pub enum ConstValueKind: u8 {
    Null,
    Number,
    String,
    Boolean,
    Binary,
    Enum,
    List,
    Object,
}

/// Key-value pair in an ordered GraphQL ConstValue Object (preserving insertion order like IndexMap).
pub struct ConstObjectEntry {
    key: Name,
    value: ConstValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// A resolved GraphQL value (without variables), e.g., `1`, `"hello"`, `[1, 2]`, `{a: 1}`.
pub struct ConstValue {
    kind: ConstValueKind,
    num_val: Number,
    str_val: []u8,
    bool_val: bool,
    bin_val: []u8,
    enum_val: Name,
    list_val: std.ArrayListUnmanaged(ConstValue),
    obj_val: std.ArrayListUnmanaged(ConstObjectEntry),

    pub static fn nullValue(): ConstValue {
        return ConstValue {
            kind: ConstValueKind.Null,
            num_val: Number.fromI64(0),
            str_val: "",
            bool_val: false,
            bin_val: "",
            enum_val: Name.borrowed(""),
            list_val: .empty,
            obj_val: .empty,
        };
    }

    pub static fn fromNumber(n: Number): ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.Number;
        v.num_val = n;
        return v;
    }

    pub static fn fromI64(n: i64): ConstValue {
        return ConstValue.fromNumber(Number.fromI64(n));
    }

    pub static fn fromU64(n: u64): ConstValue {
        return ConstValue.fromNumber(Number.fromU64(n));
    }

    pub static fn fromF64(f: f64): ConstValue {
        if (n := Number.fromF64(f)) return ConstValue.fromNumber(n);
        return ConstValue.nullValue();
    }

    pub static fn fromBool(b: bool): ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.Boolean;
        v.bool_val = b;
        return v;
    }

    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.String;
        v.str_val = try unsafe { alloc.dupe(u8, s) };
        return v;
    }

    pub static fn fromBinary(alloc: std.mem.Allocator, bytes: []const u8): !ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.Binary;
        v.bin_val = try unsafe { alloc.dupe(u8, bytes) };
        return v;
    }

    pub static fn fromEnum(alloc: std.mem.Allocator, name: []const u8): !ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.Enum;
        v.enum_val = try Name.init(alloc, name);
        return v;
    }

    pub static fn emptyList(): ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.List;
        return v;
    }

    pub static fn emptyObject(): ConstValue {
        let v = ConstValue.nullValue();
        v.kind = ConstValueKind.Object;
        return v;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            ConstValueKind.String => {
                if (_.str_val.len > 0) unsafe { alloc.free(_.str_val); }
                _.str_val = "";
            },
            ConstValueKind.Binary => {
                if (_.bin_val.len > 0) unsafe { alloc.free(_.bin_val); }
                _.bin_val = "";
            },
            ConstValueKind.Enum => _.enum_val.deinit(alloc),
            ConstValueKind.List => {
                for (*item of _.list_val.items) item.deinit(alloc);
                _.list_val.deinit(alloc);
            },
            ConstValueKind.Object => {
                for (*entry of _.obj_val.items) entry.deinit(alloc);
                _.obj_val.deinit(alloc);
            },
            else => {},
        }
        _.kind = ConstValueKind.Null;
    }

    pub fn clone(alloc: std.mem.Allocator): !ConstValue {
        return switch (_.kind) {
            ConstValueKind.Null => ConstValue.nullValue(),
            ConstValueKind.Number => ConstValue.fromNumber(_.num_val),
            ConstValueKind.Boolean => ConstValue.fromBool(_.bool_val),
            ConstValueKind.String => try ConstValue.fromStr(alloc, _.str_val),
            ConstValueKind.Binary => try ConstValue.fromBinary(alloc, _.bin_val),
            ConstValueKind.Enum => try ConstValue.fromEnum(alloc, _.enum_val.asStr()),
            ConstValueKind.List => blk: {
                let res = ConstValue.emptyList();
                errdefer res.deinit(alloc);
                for (item of _.list_val.items) {
                    try res.list_val.append(alloc, try item.clone(alloc));
                }
                break :blk res;
            },
            ConstValueKind.Object => blk: {
                let res = ConstValue.emptyObject();
                errdefer res.deinit(alloc);
                for (entry of _.obj_val.items) {
                    let k = try entry.key.clone(alloc);
                    errdefer k.deinit(alloc);
                    let v = try entry.value.clone(alloc);
                    try res.obj_val.append(alloc, ConstObjectEntry { key: k, value: v });
                }
                break :blk res;
            },
        };
    }

    pub fn listPush(*_, alloc: std.mem.Allocator, item: ConstValue): !void {
        if (_.kind != ConstValueKind.List) return error.NotAList;
        try _.list_val.append(alloc, item);
    }

    pub fn objectInsert(*_, alloc: std.mem.Allocator, key_str: []const u8, val: ConstValue): !void {
        if (_.kind != ConstValueKind.Object) return error.NotAnObject;
        for (*entry of _.obj_val.items) {
            if (entry.key.eqlStr(key_str)) {
                entry.value.deinit(alloc);
                entry.value = val;
                return;
            }
        }
        const k = try Name.init(alloc, key_str);
        try _.obj_val.append(alloc, ConstObjectEntry { key: k, value: val });
    }

    pub fn objectGet(key_str: []const u8): (*const ConstValue)? {
        if (_.kind != ConstValueKind.Object) return null;
        const items = _.obj_val.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].key.eqlStr(key_str)) return &items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn isNull(): bool { return _.kind == ConstValueKind.Null; }

    /// Upstream PartialEq semantics: Enum and String compare equal if their string contents match!
    pub fn eql(other: *const ConstValue): bool {
        if (_.kind == ConstValueKind.Null && other.kind == ConstValueKind.Null) return true;
        if (_.kind == ConstValueKind.Number && other.kind == ConstValueKind.Number) return _.num_val.eql(other.num_val);
        if (_.kind == ConstValueKind.Boolean && other.kind == ConstValueKind.Boolean) return _.bool_val == other.bool_val;
        if (_.kind == ConstValueKind.String && other.kind == ConstValueKind.String) return std.mem.eql(u8, _.str_val, other.str_val);
        if (_.kind == ConstValueKind.Enum && other.kind == ConstValueKind.String) return _.enum_val.eqlStr(other.str_val);
        if (_.kind == ConstValueKind.String && other.kind == ConstValueKind.Enum) return other.enum_val.eqlStr(_.str_val);
        if (_.kind == ConstValueKind.Enum && other.kind == ConstValueKind.Enum) return _.enum_val.eql(other.enum_val);
        if (_.kind == ConstValueKind.Binary && other.kind == ConstValueKind.Binary) return std.mem.eql(u8, _.bin_val, other.bin_val);

        if (_.kind == ConstValueKind.List && other.kind == ConstValueKind.List) {
            if (_.list_val.items.len != other.list_val.items.len) return false;
            let i: usize = 0;
            while (i < _.list_val.items.len) {
                if (!_.list_val.items[i].eql(&other.list_val.items[i])) return false;
                i += 1;
            }
            return true;
        }

        if (_.kind == ConstValueKind.Object && other.kind == ConstValueKind.Object) {
            if (_.obj_val.items.len != other.obj_val.items.len) return false;
            for (entry of _.obj_val.items) {
                const bv = other.objectGet(entry.key.asStr()) orelse return false;
                if (!entry.value.eql(bv)) return false;
            }
            return true;
        }

        return false;
    }

    /// Format this ConstValue in GraphQL syntax (Display impl).
    pub fn formatTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.kind) {
            ConstValueKind.Null => try out.appendSlice(alloc, "null"),
            ConstValueKind.Number => try _.num_val.formatTo(alloc, out),
            ConstValueKind.Boolean => try out.appendSlice(alloc, if (_.bool_val) "true" else "false"),
            ConstValueKind.String => try writeQuoted(alloc, _.str_val, out),
            ConstValueKind.Binary => try writeBinary(alloc, _.bin_val, out),
            ConstValueKind.Enum => try out.appendSlice(alloc, _.enum_val.asStr()),
            ConstValueKind.List => {
                try out.append(alloc, '[');
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try _.list_val.items[i].formatTo(alloc, out);
                    i += 1;
                }
                try out.append(alloc, ']');
            },
            ConstValueKind.Object => {
                try out.append(alloc, '{');
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try out.appendSlice(alloc, _.obj_val.items[i].key.asStr());
                    try out.appendSlice(alloc, ": ");
                    try _.obj_val.items[i].value.formatTo(alloc, out);
                    i += 1;
                }
                try out.append(alloc, '}');
            },
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.formatTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }
}

/// Write a double-quoted escaped string matching GraphQL/JSON Display rules.
pub fn writeQuoted(alloc: std.mem.Allocator, s: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.append(alloc, '"');
    for (c of s) {
        switch (c) {
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            else => {
                if (c < 0x20 || c == 0x7f) {
                    const esc = try std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{c});
                    defer { unsafe { alloc.free(esc); } }
                    try out.appendSlice(alloc, esc);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}

/// Write binary bytes as a decimal byte array `[b0, b1, ...]`.
pub fn writeBinary(alloc: std.mem.Allocator, bytes: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    try out.append(alloc, '[');
    let i: usize = 0;
    while (i < bytes.len) {
        if (i > 0) try out.appendSlice(alloc, ", ");
        const num_s = try std.fmt.allocPrint(alloc, "{d}", .{bytes[i]});
        defer { unsafe { alloc.free(num_s); } }
        try out.appendSlice(alloc, num_s);
        i += 1;
    }
    try out.append(alloc, ']');
}
