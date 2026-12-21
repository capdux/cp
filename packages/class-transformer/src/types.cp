// class-transformer/src/types.cp — Enums, Options & Dynamic Object/Plain Value Model
const std = @import("std");
import { strEq } from "cap:ascii";

pub err TransformError {
    InvalidJson,
    CircularReference,
    TypeMismatch,
    MissingClass,
    OutOfMemory,
}

pub enum TransformationType {
    PLAIN_TO_CLASS,
    CLASS_TO_PLAIN,
    CLASS_TO_CLASS,
}

pub enum ExclusionStrategy {
    exposeAll,
    excludeAll,
}

pub struct ClassTransformOptions {
    pub strategy: ExclusionStrategy? = null,
    pub exclude_prefixes: []const []const u8 = &.{},
    pub ignore_decorators: bool = false,
    pub groups: []const []const u8 = &.{},
    pub version: f64? = null,
    pub exclude_extraneous_values: bool = false,
    pub enable_implicit_conversion: bool = false,
    pub expose_default_values: bool = false,
    pub expose_unset_fields: bool = true,
    pub enable_circular_check: bool = false,

    pub static fn defaults(): ClassTransformOptions {
        return ClassTransformOptions{};
    }
}

pub struct ExposeOptions {
    pub name: ([]const u8)? = null,
    pub since: f64? = null,
    pub until: f64? = null,
    pub groups: []const []const u8 = &.{},
    pub to_class_only: bool = false,
    pub to_plain_only: bool = false,
}

pub struct ExcludeOptions {
    pub to_class_only: bool = false,
    pub to_plain_only: bool = false,
}

pub struct TransformOptions {
    pub since: f64? = null,
    pub until: f64? = null,
    pub groups: []const []const u8 = &.{},
    pub to_class_only: bool = false,
    pub to_plain_only: bool = false,
}

pub struct DiscriminatorSubType {
    pub value: []const u8,
    pub name: []const u8,
}

pub struct TypeDiscriminator {
    pub property: []const u8,
    pub sub_types: []const DiscriminatorSubType,
    pub keep_discriminator_property: bool = false,
}

pub struct TypeOptions {
    pub target_type: []const u8,
    pub discriminator: TypeDiscriminator? = null,
}

pub enum ValueKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object,
}

pub struct PropEntry {
    pub key: []u8,
    pub value: Value,
}

pub struct Value {
    pub kind: ValueKind = .Null,
    pub bool_val: bool = false,
    pub int_val: i64 = 0,
    pub float_val: f64 = 0.0,
    pub str_val: []u8 = &.{},
    pub array_items: std.ArrayList(Value) = .empty,
    pub object_props: std.ArrayList(PropEntry) = .empty,
    pub class_name: ([]u8)? = null,

    pub static fn nullVal(): Value {
        return Value{ kind: .Null };
    }

    pub static fn boolVal(b: bool): Value {
        return Value{ kind: .Bool, bool_val: b };
    }

    pub static fn intVal(n: i64): Value {
        return Value{ kind: .Int, int_val: n };
    }

    pub static fn floatVal(f: f64): Value {
        return Value{ kind: .Float, float_val: f };
    }

    pub static fn stringVal(allocator: std.mem.Allocator, s: []const u8): !Value {
        return Value{ kind: .String, str_val: try unsafe { allocator.dupe(u8, s) } };
    }

    pub static fn arrayVal(): Value {
        return Value{ kind: .Array };
    }

    pub static fn objectVal(allocator: std.mem.Allocator, cls: ([]const u8)?): !Value {
        let cname: ([]u8)? = null;
        if (c := cls) cname = try unsafe { allocator.dupe(u8, c) };
        return Value{ kind: .Object, class_name: cname };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == .String && _.str_val.len > 0) {
            unsafe { allocator.free(_.str_val); }
            _.str_val = &.{};
        }
        let i: usize = 0;
        while (i < _.array_items.items.len) {
            _.array_items.items[i].deinit(allocator);
            i += 1;
        }
        _.array_items.deinit(allocator);

        let j: usize = 0;
        while (j < _.object_props.items.len) {
            unsafe { allocator.free(_.object_props.items[j].key); }
            _.object_props.items[j].value.deinit(allocator);
            j += 1;
        }
        _.object_props.deinit(allocator);
        if (c := _.class_name) {
            unsafe { allocator.free(c); }
            _.class_name = null;
        }
    }

    pub fn setProp(*_, allocator: std.mem.Allocator, key: []const u8, val: Value): !void {
        let i: usize = 0;
        while (i < _.object_props.items.len) {
            if (strEq(_.object_props.items[i].key, key)) {
                _.object_props.items[i].value.deinit(allocator);
                _.object_props.items[i].value = val;
                return;
            }
            i += 1;
        }
        try _.object_props.append(allocator, PropEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            value: val,
        });
    }

    pub fn getProp(*_, key: []const u8): (*const Value)? {
        let i: usize = 0;
        while (i < _.object_props.items.len) {
            if (strEq(_.object_props.items[i].key, key)) return &_.object_props.items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn hasProp(key: []const u8): bool {
        for (p of _.object_props.items) {
            if (strEq(p.key, key)) return true;
        }
        return false;
    }

    pub fn clone(allocator: std.mem.Allocator): !Value {
        return switch (_.kind) {
            .Null => Value.nullVal(),
            .Bool => Value.boolVal(_.bool_val),
            .Int => Value.intVal(_.int_val),
            .Float => Value.floatVal(_.float_val),
            .String => try Value.stringVal(allocator, _.str_val),
            .Array => {
                let arr = Value.arrayVal();
                errdefer arr.deinit(allocator);
                for (item of _.array_items.items) {
                    try arr.array_items.append(allocator, try item.clone(allocator));
                }
                return arr;
            },
            .Object => {
                let obj = try Value.objectVal(allocator, _.class_name);
                errdefer obj.deinit(allocator);
                for (p of _.object_props.items) {
                    try obj.setProp(allocator, p.key, try p.value.clone(allocator));
                }
                return obj;
            },
        };
    }

    pub static fn fromStdJson(allocator: std.mem.Allocator, jv: std.json.Value): !Value {
        return switch (jv) {
            .null => Value.nullVal(),
            .bool => |b| Value.boolVal(b),
            .integer => |n| Value.intVal(n),
            .float => |f| Value.floatVal(f),
            .number_string => |ns| {
                if (iv := std.fmt.parseInt(i64, ns, 10) catch null) return Value.intVal(iv);
                if (fv := std.fmt.parseFloat(f64, ns) catch null) return Value.floatVal(fv);
                return try Value.stringVal(allocator, ns);
            },
            .string => |s| try Value.stringVal(allocator, s),
            .array => |arr| {
                let out = Value.arrayVal();
                errdefer out.deinit(allocator);
                for (item of arr.items) {
                    try out.array_items.append(allocator, try Value.fromStdJson(allocator, item));
                }
                return out;
            },
            .object => |obj| {
                let out = try Value.objectVal(allocator, null);
                errdefer out.deinit(allocator);
                let it = obj.iterator();
                while (entry := it.next()) {
                    try out.setProp(allocator, entry.key_ptr.*, try Value.fromStdJson(allocator, entry.value_ptr.*));
                }
                return out;
            },
        };
    }

    pub static fn parseJson(allocator: std.mem.Allocator, json_text: []const u8): !Value {
        let doc = std.json.parseFromSlice(std.json.Value, allocator, json_text, .{}) catch return error.InvalidJson;
        defer doc.deinit();
        return try Value.fromStdJson(allocator, doc.value);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try writeValueJson(allocator, &out, _);
        return try out.toOwnedSlice(allocator);
    }
}

fn writeEscapedStr(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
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

fn writeValueJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8), v: *const Value): !void {
    switch (v.kind) {
        .Null => try out.appendSlice(allocator, "null"),
        .Bool => try out.appendSlice(allocator, if (v.bool_val) "true" else "false"),
        .Int => {
            let buf: [32]u8 = undefined;
            const s = try std.fmt.bufPrint(&buf, "{d}", .{v.int_val});
            try out.appendSlice(allocator, s);
        },
        .Float => {
            let buf: [64]u8 = undefined;
            const s = try std.fmt.bufPrint(&buf, "{d}", .{v.float_val});
            try out.appendSlice(allocator, s);
        },
        .String => try writeEscapedStr(allocator, out, v.str_val),
        .Array => {
            try out.append(allocator, '[');
            let i: usize = 0;
            while (i < v.array_items.items.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeValueJson(allocator, out, &v.array_items.items[i]);
                i += 1;
            }
            try out.append(allocator, ']');
        },
        .Object => {
            try out.append(allocator, '{');
            let i: usize = 0;
            while (i < v.object_props.items.len) {
                if (i > 0) try out.append(allocator, ',');
                try writeEscapedStr(allocator, out, v.object_props.items[i].key);
                try out.append(allocator, ':');
                try writeValueJson(allocator, out, &v.object_props.items[i].value);
                i += 1;
            }
            try out.append(allocator, '}');
        },
    }
}
