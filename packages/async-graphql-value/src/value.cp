// GraphQL Value (ConstValue + Variables) with resolution into ConstValue.
// Mirrors crates.io/async-graphql-value Value.
const std = @import("std");
import { Name, Number } from "./name.cp";
import { ConstValue, ConstValueKind, ConstObjectEntry, writeQuoted, writeBinary } from "./const_value.cp";

pub enum ValueKind: u8 {
    Variable,
    Null,
    Number,
    String,
    Boolean,
    Binary,
    Enum,
    List,
    Object,
}

pub struct ValueObjectEntry {
    key: Name,
    value: Value,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// A GraphQL value that may contain variables (`$name`), e.g. `1`, `$id`, `{a: [$x]}`.
pub struct Value {
    kind: ValueKind,
    var_name: Name,
    num_val: Number,
    str_val: []u8,
    bool_val: bool,
    bin_val: []u8,
    enum_val: Name,
    list_val: std.ArrayListUnmanaged(Value),
    obj_val: std.ArrayListUnmanaged(ValueObjectEntry),

    pub static fn nullValue(): Value {
        return Value {
            kind: ValueKind.Null,
            var_name: Name.borrowed(""),
            num_val: Number.fromI64(0),
            str_val: "",
            bool_val: false,
            bin_val: "",
            enum_val: Name.borrowed(""),
            list_val: .empty,
            obj_val: .empty,
        };
    }

    pub static fn fromVariable(alloc: std.mem.Allocator, name: []const u8): !Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Variable;
        v.var_name = try Name.init(alloc, name);
        return v;
    }

    pub static fn fromNumber(n: Number): Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Number;
        v.num_val = n;
        return v;
    }

    pub static fn fromI64(n: i64): Value { return Value.fromNumber(Number.fromI64(n)); }
    pub static fn fromU64(n: u64): Value { return Value.fromNumber(Number.fromU64(n)); }
    pub static fn fromF64(f: f64): Value {
        if (n := Number.fromF64(f)) return Value.fromNumber(n);
        return Value.nullValue();
    }

    pub static fn fromBool(b: bool): Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Boolean;
        v.bool_val = b;
        return v;
    }

    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !Value {
        let v = Value.nullValue();
        v.kind = ValueKind.String;
        v.str_val = try unsafe { alloc.dupe(u8, s) };
        return v;
    }

    pub static fn fromBinary(alloc: std.mem.Allocator, bytes: []const u8): !Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Binary;
        v.bin_val = try unsafe { alloc.dupe(u8, bytes) };
        return v;
    }

    pub static fn fromEnum(alloc: std.mem.Allocator, name: []const u8): !Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Enum;
        v.enum_val = try Name.init(alloc, name);
        return v;
    }

    pub static fn emptyList(): Value {
        let v = Value.nullValue();
        v.kind = ValueKind.List;
        return v;
    }

    pub static fn emptyObject(): Value {
        let v = Value.nullValue();
        v.kind = ValueKind.Object;
        return v;
    }

    /// Promote a ConstValue into a Value (deep clone).
    pub static fn fromConst(alloc: std.mem.Allocator, cv: *const ConstValue): !Value {
        return switch (cv.kind) {
            ConstValueKind.Null => Value.nullValue(),
            ConstValueKind.Number => Value.fromNumber(cv.num_val),
            ConstValueKind.Boolean => Value.fromBool(cv.bool_val),
            ConstValueKind.String => try Value.fromStr(alloc, cv.str_val),
            ConstValueKind.Binary => try Value.fromBinary(alloc, cv.bin_val),
            ConstValueKind.Enum => try Value.fromEnum(alloc, cv.enum_val.asStr()),
            ConstValueKind.List => blk: {
                let res = Value.emptyList();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < cv.list_val.items.len) {
                    try res.list_val.append(alloc, try Value.fromConst(alloc, &cv.list_val.items[i]));
                    i += 1;
                }
                break :blk res;
            },
            ConstValueKind.Object => blk: {
                let res = Value.emptyObject();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < cv.obj_val.items.len) {
                    let k = try cv.obj_val.items[i].key.clone(alloc);
                    errdefer k.deinit(alloc);
                    let v = try Value.fromConst(alloc, &cv.obj_val.items[i].value);
                    try res.obj_val.append(alloc, ValueObjectEntry { key: k, value: v });
                    i += 1;
                }
                break :blk res;
            },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            ValueKind.Variable => _.var_name.deinit(alloc),
            ValueKind.String => {
                if (_.str_val.len > 0) unsafe { alloc.free(_.str_val); }
                _.str_val = "";
            },
            ValueKind.Binary => {
                if (_.bin_val.len > 0) unsafe { alloc.free(_.bin_val); }
                _.bin_val = "";
            },
            ValueKind.Enum => _.enum_val.deinit(alloc),
            ValueKind.List => {
                for (*item of _.list_val.items) item.deinit(alloc);
                _.list_val.deinit(alloc);
            },
            ValueKind.Object => {
                for (*entry of _.obj_val.items) entry.deinit(alloc);
                _.obj_val.deinit(alloc);
            },
            else => {},
        }
        _.kind = ValueKind.Null;
    }

    pub fn clone(alloc: std.mem.Allocator): !Value {
        return switch (_.kind) {
            ValueKind.Variable => try Value.fromVariable(alloc, _.var_name.asStr()),
            ValueKind.Null => Value.nullValue(),
            ValueKind.Number => Value.fromNumber(_.num_val),
            ValueKind.Boolean => Value.fromBool(_.bool_val),
            ValueKind.String => try Value.fromStr(alloc, _.str_val),
            ValueKind.Binary => try Value.fromBinary(alloc, _.bin_val),
            ValueKind.Enum => try Value.fromEnum(alloc, _.enum_val.asStr()),
            ValueKind.List => blk: {
                let res = Value.emptyList();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    try res.list_val.append(alloc, try _.list_val.items[i].clone(alloc));
                    i += 1;
                }
                break :blk res;
            },
            ValueKind.Object => blk: {
                let res = Value.emptyObject();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    let k = try _.obj_val.items[i].key.clone(alloc);
                    errdefer k.deinit(alloc);
                    let v = try _.obj_val.items[i].value.clone(alloc);
                    try res.obj_val.append(alloc, ValueObjectEntry { key: k, value: v });
                    i += 1;
                }
                break :blk res;
            },
        };
    }

    pub fn listPush(*_, alloc: std.mem.Allocator, item: Value): !void {
        if (_.kind != ValueKind.List) return error.NotAList;
        try _.list_val.append(alloc, item);
    }

    pub fn objectInsert(*_, alloc: std.mem.Allocator, key_str: []const u8, val: Value): !void {
        if (_.kind != ValueKind.Object) return error.NotAnObject;
        for (*entry of _.obj_val.items) {
            if (entry.key.eqlStr(key_str)) {
                entry.value.deinit(alloc);
                entry.value = val;
                return;
            }
        }
        const k = try Name.init(alloc, key_str);
        try _.obj_val.append(alloc, ValueObjectEntry { key: k, value: val });
    }

    pub fn objectGet(key_str: []const u8): (*const Value)? {
        if (_.kind != ValueKind.Object) return null;
        const items = _.obj_val.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].key.eqlStr(key_str)) return &items[i].value;
            i += 1;
        }
        return null;
    }

    /// Convert to ConstValue if no variables are present; returns null if any Variable is encountered.
    pub fn intoConst(alloc: std.mem.Allocator): !ConstValue? {
        return switch (_.kind) {
            ValueKind.Variable => null,
            ValueKind.Null => ConstValue.nullValue(),
            ValueKind.Number => ConstValue.fromNumber(_.num_val),
            ValueKind.Boolean => ConstValue.fromBool(_.bool_val),
            ValueKind.String => try ConstValue.fromStr(alloc, _.str_val),
            ValueKind.Binary => try ConstValue.fromBinary(alloc, _.bin_val),
            ValueKind.Enum => try ConstValue.fromEnum(alloc, _.enum_val.asStr()),
            ValueKind.List => blk: {
                let res = ConstValue.emptyList();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    const resolved = (try _.list_val.items[i].intoConst(alloc)) orelse {
                        res.deinit(alloc);
                        return null;
                    };
                    try res.list_val.append(alloc, resolved);
                    i += 1;
                }
                break :blk res;
            },
            ValueKind.Object => blk: {
                let res = ConstValue.emptyObject();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    const resolved = (try _.obj_val.items[i].value.intoConst(alloc)) orelse {
                        res.deinit(alloc);
                        return null;
                    };
                    let k = try _.obj_val.items[i].key.clone(alloc);
                    errdefer k.deinit(alloc);
                    try res.obj_val.append(alloc, ConstObjectEntry { key: k, value: resolved });
                    i += 1;
                }
                break :blk res;
            },
        };
    }

    /// Resolve this Value into a ConstValue by looking up variables in a `ConstValue` object map.
    pub fn resolveWithObject(alloc: std.mem.Allocator, vars_obj: *const ConstValue): !ConstValue {
        return switch (_.kind) {
            ValueKind.Variable => blk: {
                if (found := vars_obj.objectGet(_.var_name.asStr())) {
                    break :blk try found.clone(alloc);
                }
                return error.UnknownVariable;
            },
            ValueKind.Null => ConstValue.nullValue(),
            ValueKind.Number => ConstValue.fromNumber(_.num_val),
            ValueKind.Boolean => ConstValue.fromBool(_.bool_val),
            ValueKind.String => try ConstValue.fromStr(alloc, _.str_val),
            ValueKind.Binary => try ConstValue.fromBinary(alloc, _.bin_val),
            ValueKind.Enum => try ConstValue.fromEnum(alloc, _.enum_val.asStr()),
            ValueKind.List => blk: {
                let res = ConstValue.emptyList();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    try res.list_val.append(alloc, try _.list_val.items[i].resolveWithObject(alloc, vars_obj));
                    i += 1;
                }
                break :blk res;
            },
            ValueKind.Object => blk: {
                let res = ConstValue.emptyObject();
                errdefer res.deinit(alloc);
                let i: usize = 0;
                while (i < _.obj_val.items.len) {
                    let resolved = try _.obj_val.items[i].value.resolveWithObject(alloc, vars_obj);
                    errdefer resolved.deinit(alloc);
                    let k = try _.obj_val.items[i].key.clone(alloc);
                    errdefer k.deinit(alloc);
                    try res.obj_val.append(alloc, ConstObjectEntry { key: k, value: resolved });
                    i += 1;
                }
                break :blk res;
            },
        };
    }

    pub fn eql(other: *const Value): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            ValueKind.Variable => _.var_name.eql(other.var_name),
            ValueKind.Null => true,
            ValueKind.Number => _.num_val.eql(other.num_val),
            ValueKind.Boolean => _.bool_val == other.bool_val,
            ValueKind.String => std.mem.eql(u8, _.str_val, other.str_val),
            ValueKind.Binary => std.mem.eql(u8, _.bin_val, other.bin_val),
            ValueKind.Enum => _.enum_val.eql(other.enum_val),
            ValueKind.List => blk: {
                if (_.list_val.items.len != other.list_val.items.len) break :blk false;
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    if (!_.list_val.items[i].eql(&other.list_val.items[i])) break :blk false;
                    i += 1;
                }
                break :blk true;
            },
            ValueKind.Object => blk: {
                if (_.obj_val.items.len != other.obj_val.items.len) break :blk false;
                for (entry of _.obj_val.items) {
                    const bv = other.objectGet(entry.key.asStr()) orelse break :blk false;
                    if (!entry.value.eql(bv)) break :blk false;
                }
                break :blk true;
            },
        };
    }

    pub fn formatTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.kind) {
            ValueKind.Variable => {
                try out.append(alloc, '$');
                try out.appendSlice(alloc, _.var_name.asStr());
            },
            ValueKind.Null => try out.appendSlice(alloc, "null"),
            ValueKind.Number => try _.num_val.formatTo(alloc, out),
            ValueKind.Boolean => try out.appendSlice(alloc, if (_.bool_val) "true" else "false"),
            ValueKind.String => try writeQuoted(alloc, _.str_val, out),
            ValueKind.Binary => try writeBinary(alloc, _.bin_val, out),
            ValueKind.Enum => try out.appendSlice(alloc, _.enum_val.asStr()),
            ValueKind.List => {
                try out.append(alloc, '[');
                let i: usize = 0;
                while (i < _.list_val.items.len) {
                    if (i > 0) try out.appendSlice(alloc, ", ");
                    try _.list_val.items[i].formatTo(alloc, out);
                    i += 1;
                }
                try out.append(alloc, ']');
            },
            ValueKind.Object => {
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
