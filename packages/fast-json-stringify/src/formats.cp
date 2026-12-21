import { strEq, startsWith, isDigit, isAlnum } from "cap:ascii";
import { JsonKind, JsonValue } from "./value.cp";
import { SchemaType, SchemaFormat, SchemaNode, RefResolver } from "./schema.cp";
import { ValidationErrorInfo, ValidationResult } from "./validator.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct Draft07KeywordSpec {
    pub name: []const u8,
    pub expects_object: bool = false,
    pub expects_array: bool = false,
    pub expects_string: bool = false,
    pub expects_bool: bool = false,
    pub expects_number: bool = false,
    pub expects_non_neg_int: bool = false,
}

pub const DRAFT07_KEYWORDS: [39]Draft07KeywordSpec = .{
    Draft07KeywordSpec{ .name = "$id", .expects_string = true },
    Draft07KeywordSpec{ .name = "$schema", .expects_string = true },
    Draft07KeywordSpec{ .name = "$ref", .expects_string = true },
    Draft07KeywordSpec{ .name = "$comment", .expects_string = true },
    Draft07KeywordSpec{ .name = "title", .expects_string = true },
    Draft07KeywordSpec{ .name = "description", .expects_string = true },
    Draft07KeywordSpec{ .name = "default" },
    Draft07KeywordSpec{ .name = "readOnly", .expects_bool = true },
    Draft07KeywordSpec{ .name = "writeOnly", .expects_bool = true },
    Draft07KeywordSpec{ .name = "examples", .expects_array = true },
    Draft07KeywordSpec{ .name = "multipleOf", .expects_number = true },
    Draft07KeywordSpec{ .name = "maximum", .expects_number = true },
    Draft07KeywordSpec{ .name = "exclusiveMaximum", .expects_number = true },
    Draft07KeywordSpec{ .name = "minimum", .expects_number = true },
    Draft07KeywordSpec{ .name = "exclusiveMinimum", .expects_number = true },
    Draft07KeywordSpec{ .name = "maxLength", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "minLength", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "pattern", .expects_string = true },
    Draft07KeywordSpec{ .name = "additionalItems" },
    Draft07KeywordSpec{ .name = "items" },
    Draft07KeywordSpec{ .name = "maxItems", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "minItems", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "uniqueItems", .expects_bool = true },
    Draft07KeywordSpec{ .name = "contains", .expects_object = true },
    Draft07KeywordSpec{ .name = "maxProperties", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "minProperties", .expects_non_neg_int = true },
    Draft07KeywordSpec{ .name = "required", .expects_array = true },
    Draft07KeywordSpec{ .name = "additionalProperties" },
    Draft07KeywordSpec{ .name = "definitions", .expects_object = true },
    Draft07KeywordSpec{ .name = "$defs", .expects_object = true },
    Draft07KeywordSpec{ .name = "properties", .expects_object = true },
    Draft07KeywordSpec{ .name = "patternProperties", .expects_object = true },
    Draft07KeywordSpec{ .name = "const" },
    Draft07KeywordSpec{ .name = "enum", .expects_array = true },
    Draft07KeywordSpec{ .name = "type" },
    Draft07KeywordSpec{ .name = "format", .expects_string = true },
    Draft07KeywordSpec{ .name = "nullable", .expects_bool = true },
    Draft07KeywordSpec{ .name = "allOf", .expects_array = true },
    Draft07KeywordSpec{ .name = "anyOf", .expects_array = true },
};

pub fn isKnownSimpleTypeName(s: []const u8): bool {
    return strEq(s, "array") or
        strEq(s, "boolean") or
        strEq(s, "integer") or
        strEq(s, "null") or
        strEq(s, "number") or
        strEq(s, "object") or
        strEq(s, "string");
}

pub fn checkFormatHostname(s: []const u8): bool {
    if (s.len == 0 or s.len > 253) return false;
    let it = std.mem.splitScalar(u8, s, '.');
    while (label := it.next()) {
        if (label.len == 0 or label.len > 63) return false;
        if (label[0] == '-' or label[label.len - 1] == '-') return false;
        for (c of label) {
            if (!isAlnum(c) and c != '-') return false;
        }
    }
    return true;
}

pub fn checkFormatIpv6(s: []const u8): bool {
    if (s.len < 2 or s.len > 39) return false;
    let colon_count: usize = 0;
    let double_colon: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == ':') {
            colon_count += 1;
            if (i + 1 < s.len and s[i + 1] == ':') {
                double_colon += 1;
                if (double_colon > 1) return false;
            }
        } else if (!((c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F'))) {
            return false;
        }
        i += 1;
    }
    return colon_count >= 2 and colon_count <= 7;
}

pub fn checkFormatJsonPointer(s: []const u8): bool {
    if (s.len == 0) return true;
    if (s[0] != '/') return false;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '~') {
            if (i + 1 >= s.len) return false;
            if (s[i + 1] != '0' and s[i + 1] != '1') return false;
            i += 2;
            continue;
        }
        i += 1;
    }
    return true;
}

pub fn checkFormatUriReference(s: []const u8): bool {
    for (c of s) {
        if (c <= 0x20 or c == '<' or c == '>' or c == '"' or c == '{' or c == '}' or c == '|' or c == '\\' or c == '^' or c == '`') {
            return false;
        }
    }
    return true;
}

pub fn escapeRefForAjv(alloc: std.mem.Allocator, ref_str: []const u8): ![]u8 {
    const hash = std.mem.indexOfScalar(u8, ref_str, '#') orelse return unsafe { alloc.dupe(u8, ref_str) };
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(ref_str[0..hash]);
    for (c of ref_str[hash..]) {
        if (c == '%') try out.appendSlice("%25")
        else try out.appendByte(c);
    }
    return out.toOwnedSlice();
}

pub fn validateDraft07JsonValue(alloc: std.mem.Allocator, jv: JsonValue, path: []const u8, errs: *std.ArrayList(ValidationErrorInfo), depth: usize): !void {
    if (depth > 32) return;
    if (jv.kind == JsonKind.bool_val) return;
    if (jv.kind != JsonKind.object_val) {
        try errs.append(alloc, ValidationErrorInfo{
            .path = path,
            .keyword = "type",
            .detail = "Schema must be an object or boolean",
        });
        return;
    }

    for (entry of jv.obj_v) {
        const k = entry.key;
        const v = entry.value;
        if (strEq(k, "type")) {
            if (v.kind == JsonKind.str_val) {
                if (!isKnownSimpleTypeName(v.str_v)) {
                    try errs.append(alloc, ValidationErrorInfo{
                        .path = path,
                        .keyword = "type",
                        .detail = "Unknown JSON Schema simple type",
                    });
                }
            } else if (v.kind == JsonKind.array_val) {
                if (v.arr_v.len == 0) {
                    try errs.append(alloc, ValidationErrorInfo{
                        .path = path,
                        .keyword = "type",
                        .detail = "Type array must not be empty",
                    });
                }
                for (item of v.arr_v) {
                    if (item.kind != JsonKind.str_val or !isKnownSimpleTypeName(item.str_v)) {
                        try errs.append(alloc, ValidationErrorInfo{
                            .path = path,
                            .keyword = "type",
                            .detail = "Invalid entry in type array",
                        });
                    }
                }
            } else {
                try errs.append(alloc, ValidationErrorInfo{
                    .path = path,
                    .keyword = "type",
                    .detail = "type must be string or array of strings",
                });
            }
            continue;
        }

        if (strEq(k, "multipleOf")) {
            const num = if (v.kind == JsonKind.int_val) @as(f64, @floatFromInt(v.int_v))
                else if (v.kind == JsonKind.float_val) v.float_v
                else -1.0;
            if (num <= 0.0) {
                try errs.append(alloc, ValidationErrorInfo{
                    .path = path,
                    .keyword = "multipleOf",
                    .detail = "multipleOf must be strictly positive",
                });
            }
            continue;
        }

        if (strEq(k, "required")) {
            if (v.kind != JsonKind.array_val) {
                try errs.append(alloc, ValidationErrorInfo{
                    .path = path,
                    .keyword = "required",
                    .detail = "required must be an array of strings",
                });
            } else {
                for (item of v.arr_v) {
                    if (item.kind != JsonKind.str_val) {
                        try errs.append(alloc, ValidationErrorInfo{
                            .path = path,
                            .keyword = "required",
                            .detail = "required items must be strings",
                        });
                    }
                }
            }
            continue;
        }

        if (strEq(k, "properties") or strEq(k, "patternProperties") or strEq(k, "definitions") or strEq(k, "$defs")) {
            if (v.kind != JsonKind.object_val) {
                try errs.append(alloc, ValidationErrorInfo{
                    .path = path,
                    .keyword = k,
                    .detail = "Keyword value must be an object",
                });
            } else {
                for (sub of v.obj_v) {
                    const sub_path = try std.fmt.allocPrint(alloc, "{s}/{s}/{s}", .{ path, k, sub.key });
                    try validateDraft07JsonValue(alloc, sub.value, sub_path, errs, depth + 1);
                }
            }
            continue;
        }

        if (strEq(k, "allOf") or strEq(k, "anyOf") or strEq(k, "oneOf")) {
            if (v.kind != JsonKind.array_val or v.arr_v.len == 0) {
                try errs.append(alloc, ValidationErrorInfo{
                    .path = path,
                    .keyword = k,
                    .detail = "Combinator must be a non-empty array of schemas",
                });
            } else {
                for (i of 0..v.arr_v.len) {
                    const ui: usize = @intCast(i);
                    const sub_path = try std.fmt.allocPrint(alloc, "{s}/{s}/{d}", .{ path, k, ui });
                    try validateDraft07JsonValue(alloc, v.arr_v[ui], sub_path, errs, depth + 1);
                }
            }
            continue;
        }

        for (spec of DRAFT07_KEYWORDS) {
            if (!strEq(spec.name, k)) continue;
            if (spec.expects_string and v.kind != JsonKind.str_val) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected string" });
            } else if (spec.expects_bool and v.kind != JsonKind.bool_val) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected boolean" });
            } else if (spec.expects_number and v.kind != JsonKind.int_val and v.kind != JsonKind.float_val) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected number" });
            } else if (spec.expects_non_neg_int and (v.kind != JsonKind.int_val or v.int_v < 0)) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected non-negative integer" });
            } else if (spec.expects_array and v.kind != JsonKind.array_val) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected array" });
            } else if (spec.expects_object and v.kind != JsonKind.object_val) {
                try errs.append(alloc, ValidationErrorInfo{ .path = path, .keyword = k, .detail = "Expected object" });
            }
            break;
        }
    }
}

pub fn validateRawSchemaJson(alloc: std.mem.Allocator, jv: JsonValue): !ValidationResult {
    let errs: std.ArrayList(ValidationErrorInfo) = .empty;
    try validateDraft07JsonValue(alloc, jv, "#", &errs, 0);
    const owned = try errs.toOwnedSlice(alloc);
    return ValidationResult{ .valid = owned.len == 0, .errors = owned };
}
