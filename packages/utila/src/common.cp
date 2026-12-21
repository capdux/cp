// Common type inspection & deep clone helpers ported from utila/lib/_common.js
const std = @import("std");
import { JsonValue, JsonField, JsonTag } from "cap:json";

pub enum ValueKind {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
    Element,
    TextNode,
    Whitespace,
}

pub fn isBareObject(val: JsonValue): bool {
    if (val.tag != .Object) return false;
    if (val.get("__class__") != null) return false;
    return true;
}

pub fn isInstance(val: JsonValue): bool {
    return !isBareObject(val);
}

fn hasNonWhitespace(s: []const u8): bool {
    for (ch of s) {
        if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') return true;
    }
    return false;
}

pub fn typeOfKind(item: JsonValue): ValueKind {
    switch (item.tag) {
        .Null => return .Null,
        .Bool => return .Bool,
        .Number => return .Number,
        .String => return .String,
        .Array => return .Array,
        .Object => {
            if (item.get("nodeName") != null) {
                if (nt := item.get("nodeType")) {
                    if (num := nt.asNumber()) {
                        if (num == 1.0) return .Element;
                        if (num == 3.0) {
                            if (nv := item.get("nodeValue")) {
                                if (s := nv.asString()) {
                                    return if (hasNonWhitespace(s)) .TextNode else .Whitespace;
                                }
                            }
                            return .Whitespace;
                        }
                    }
                }
            }
            return .Object;
        },
    }
}

pub fn typeOf(item: JsonValue): []const u8 {
    return switch (typeOfKind(item)) {
        .Null => "null",
        .Bool => "boolean",
        .Number => "number",
        .String => "string",
        .Array => "array",
        .Object => "object",
        .Element => "element",
        .TextNode => "textnode",
        .Whitespace => "whitespace",
    };
}

pub fn clone(alloc: std.mem.Allocator, item: JsonValue): anyerror!JsonValue {
    return switch (item.tag) {
        .Null => JsonValue { tag: .Null },
        .Bool => JsonValue { tag: .Bool, bool_val: item.bool_val },
        .Number => JsonValue { tag: .Number, num_val: item.num_val },
        .String => JsonValue { tag: .String, str_val: try unsafe { alloc.dupe(u8, item.str_val) } },
        .Array => cloneArray(alloc, item),
        .Object => cloneObject(alloc, item),
    };
}

pub fn cloneArray(alloc: std.mem.Allocator, item: JsonValue): anyerror!JsonValue {
    if (item.tag != .Array) return clone(alloc, item);
    let out = try unsafe { alloc.alloc(JsonValue, item.arr_val.len) };
    for (i of 0..item.arr_val.len) {
        out[i] = try clone(alloc, item.arr_val[i]);
    }
    return JsonValue { tag: .Array, arr_val: out };
}

pub fn cloneObject(alloc: std.mem.Allocator, item: JsonValue): anyerror!JsonValue {
    if (item.tag != .Object) return clone(alloc, item);
    let fields = try unsafe { alloc.alloc(JsonField, item.obj_val.len) };
    for (i of 0..item.obj_val.len) {
        fields[i] = JsonField {
            key: try unsafe { alloc.dupe(u8, item.obj_val[i].key) },
            value: try clone(alloc, item.obj_val[i].value),
        };
    }
    return JsonValue { tag: .Object, obj_val: fields };
}

pub fn valueEquals(a: JsonValue, b: JsonValue): bool {
    if (a.tag != b.tag) return false;
    return switch (a.tag) {
        .Null => true,
        .Bool => a.bool_val == b.bool_val,
        .Number => a.num_val == b.num_val,
        .String => std.mem.eql(u8, a.str_val, b.str_val),
        .Array => {
            if (a.arr_val.len != b.arr_val.len) return false;
            for (i of 0..a.arr_val.len) {
                if (!valueEquals(a.arr_val[i], b.arr_val[i])) return false;
            }
            return true;
        },
        .Object => {
            if (a.obj_val.len != b.obj_val.len) return false;
            for (i of 0..a.obj_val.len) {
                if (!std.mem.eql(u8, a.obj_val[i].key, b.obj_val[i].key)) return false;
                if (!valueEquals(a.obj_val[i].value, b.obj_val[i].value)) return false;
            }
            return true;
        },
    };
}
