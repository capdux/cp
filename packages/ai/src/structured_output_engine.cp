// Structured Output Engine: JSONPath Query Evaluator, Multi-Pass Self-Healing JSON Repairer
// (handles single quotes, trailing commas, JS comments) & Schema-Guided Type Coercion.

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { JsonSchema, JsonSchemaType, fixJson } from "./schema.cp";
import { trimWhitespace, stripMarkdownCodeFence, eqlIgnoreCase } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// JSONPath Evaluator ($.a.b[0].c, wildcards [*])
// ============================================================================

pub fn evaluateJsonPath(
    allocator: std.mem.Allocator,
    root: JSONValue,
    path_raw: string
): ![]JSONValue {
    let path = trimWhitespace(path_raw);
    if (path.len == 0 || strEq(path, "$")) {
        let out = try unsafe { allocator.alloc(JSONValue, 1) };
        out[0] = root;
        return out;
    }

    let current = std.ArrayListUnmanaged(JSONValue).empty;
    errdefer current.deinit(allocator);
    try current.append(allocator, root);

    let pos: usize = if (path[0] == '$') 1 else 0;
    while (pos < path.len) {
        if (path[pos] == '.') {
            pos += 1;
            let start = pos;
            while (pos < path.len && path[pos] != '.' && path[pos] != '[') pos += 1;
            let key = path[start..pos];
            let next_list = std.ArrayListUnmanaged(JSONValue).empty;
            for (node of current.items) {
                if (strEq(key, "*")) {
                    if (node.kind == .Object) {
                        for (e of node.obj_val) try next_list.append(allocator, e.value);
                    } else if (node.kind == .Array) {
                        for (el of node.arr_val) try next_list.append(allocator, el);
                    }
                } else if (node.kind == .Object) {
                    if (v := node.getField(key)) try next_list.append(allocator, v);
                }
            }
            current.deinit(allocator);
            current = next_list;
        } else if (path[pos] == '[') {
            pos += 1;
            let start = pos;
            while (pos < path.len && path[pos] != ']') pos += 1;
            let inside = trimWhitespace(path[start..pos]);
            if (pos < path.len && path[pos] == ']') pos += 1;

            let next_list = std.ArrayListUnmanaged(JSONValue).empty;
            for (node of current.items) {
                if (strEq(inside, "*")) {
                    if (node.kind == .Array) {
                        for (el of node.arr_val) try next_list.append(allocator, el);
                    } else if (node.kind == .Object) {
                        for (e of node.obj_val) try next_list.append(allocator, e.value);
                    }
                } else if (inside.len >= 2 && (inside[0] == '\'' || inside[0] == '"')) {
                    let key = inside[1 .. inside.len - 1];
                    if (node.kind == .Object) {
                        if (v := node.getField(key)) try next_list.append(allocator, v);
                    }
                } else if (idx := std.fmt.parseInt(usize, inside, 10) catch null) {
                    if (node.kind == .Array) {
                        if (v := node.getIndex(idx)) try next_list.append(allocator, v);
                    }
                }
            }
            current.deinit(allocator);
            current = next_list;
        } else {
            pos += 1;
        }
    }

    return try current.toOwnedSlice(allocator);
}

// ============================================================================
// Multi-Pass Self-Healing JSON Repair (Comments, Trailing Commas, Single Quotes)
// ============================================================================

pub fn stripJsonComments(allocator: std.mem.Allocator, input: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let in_str: bool = false;
    let esc: bool = false;
    let i: usize = 0;

    while (i < input.len) {
        let c = input[i];
        if (in_str) {
            try out.append(allocator, c);
            if (esc) {
                esc = false;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
            try out.append(allocator, c);
            i += 1;
            continue;
        }
        // Line comment //
        if (c == '/' && i + 1 < input.len && input[i + 1] == '/') {
            i += 2;
            while (i < input.len && input[i] != '\n') i += 1;
            continue;
        }
        // Block comment /* ... */
        if (c == '/' && i + 1 < input.len && input[i + 1] == '*') {
            i += 2;
            while (i + 1 < input.len && !(input[i] == '*' && input[i + 1] == '/')) i += 1;
            if (i + 1 < input.len) i += 2;
            continue;
        }
        try out.append(allocator, c);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn removeTrailingCommas(allocator: std.mem.Allocator, input: string): !string {
    let out = OwnedBytes.init(allocator);
    let in_str: bool = false;
    let esc: bool = false;
    let i: usize = 0;

    while (i < input.len) {
        let c = input[i];
        if (in_str) {
            try out.appendByte(c);
            if (esc) {
                esc = false;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                in_str = false;
            }
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
            try out.appendByte(c);
            i += 1;
            continue;
        }
        if (c == ',') {
            let look = i + 1;
            while (look < input.len && (input[look] == ' ' || input[look] == '\t' || input[look] == '\n' || input[look] == '\r')) {
                look += 1;
            }
            if (look < input.len && (input[look] == '}' || input[look] == ']')) {
                i += 1;
                continue;
            }
        }
        try out.appendByte(c);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn repairJsonMultiPass(allocator: std.mem.Allocator, raw: string): !JSONValue {
    let s1 = stripMarkdownCodeFence(raw);
    if (v := parseJson(allocator, s1) catch null) return v;

    let s2 = try stripJsonComments(allocator, s1);
    defer { unsafe { allocator.free(s2); } }
    if (v := parseJson(allocator, s2) catch null) return v;

    let s3 = try removeTrailingCommas(allocator, s2);
    defer { unsafe { allocator.free(s3); } }
    if (v := parseJson(allocator, s3) catch null) return v;

    let s4 = try fixJson(allocator, s3);
    defer { unsafe { allocator.free(s4); } }
    return try parseJson(allocator, s4);
}

// ============================================================================
// Schema-Guided Type Coercion (string -> int/float/bool when LLM quotes scalars)
// ============================================================================

pub fn coerceValueToSchema(allocator: std.mem.Allocator, schema: JsonSchema, val: JSONValue): !JSONValue {
    if (val.isNull()) return val;

    switch (schema.schema_type) {
        .Integer => {
            if (val.kind == .Int) return val;
            if (val.kind == .Float) return JSONValue.fromInt(@intFromFloat(val.float_val));
            if (val.kind == .String) {
                if (iv := std.fmt.parseInt(i64, trimWhitespace(val.str_val), 10) catch null) {
                    return JSONValue.fromInt(iv);
                }
            }
            return val;
        },
        .Number => {
            if (val.isNumber()) return val;
            if (val.kind == .String) {
                if (fv := std.fmt.parseFloat(f64, trimWhitespace(val.str_val)) catch null) {
                    return JSONValue.fromFloat(fv);
                }
            }
            return val;
        },
        .Boolean => {
            if (val.kind == .Bool) return val;
            if (val.kind == .String) {
                let s = trimWhitespace(val.str_val);
                if (eqlIgnoreCase(s, "true") || strEq(s, "1")) return JSONValue.fromBool(true);
                if (eqlIgnoreCase(s, "false") || strEq(s, "0")) return JSONValue.fromBool(false);
            }
            return val;
        },
        .Object => {
            if (val.kind != .Object) return val;
            let entries = try unsafe { allocator.alloc(JSONEntry, val.obj_val.len) };
            let i: usize = 0;
            while (i < val.obj_val.len) {
                let e = val.obj_val[i];
                let coerced = e.value;
                for (prop of schema.properties) {
                    if (strEq(prop.name, e.key)) {
                        coerced = try coerceValueToSchema(allocator, prop.schema.*, e.value);
                        break;
                    }
                }
                entries[i] = JSONEntry{ key: e.key, value: coerced };
                i += 1;
            }
            return JSONValue.fromObject(entries);
        },
        .Array => {
            if (val.kind != .Array) return val;
            if (item_s := schema.items) {
                let items = try unsafe { allocator.alloc(JSONValue, val.arr_val.len) };
                let i: usize = 0;
                while (i < val.arr_val.len) {
                    items[i] = try coerceValueToSchema(allocator, item_s.*, val.arr_val[i]);
                    i += 1;
                }
                return JSONValue.fromArray(items);
            }
            return val;
        },
        else => return val,
    }
}
