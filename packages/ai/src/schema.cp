// JSON Schema Builder, Validator, safeParseJSON, fixJson, parsePartialJson & repairText
// (1:1 port of ai@7.1.1 @ai-sdk/provider-utils schema + src/util/fix-json.ts + parse-partial-json.ts).

import { strEq } from "cap:ascii";
import { AIError, jsonParseError, typeValidationError } from "./errors.cp";
import { JSONValue, JSONEntry, JSONKind, parseJson, stringifyJson, jsonEqual, jsonKindName } from "./types.cp";
import { trimWhitespace, stripMarkdownCodeFence, containsStr } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// JSON Schema AST & Builders (jsonSchema / zod-like Schema wrapper)
// ============================================================================

pub enum JsonSchemaType {
    Any,
    Null,
    Boolean,
    Integer,
    Number,
    String,
    Array,
    Object,
}

pub fn schemaTypeName(t: JsonSchemaType): string {
    switch (t) {
        .Any => return "any",
        .Null => return "null",
        .Boolean => return "boolean",
        .Integer => return "integer",
        .Number => return "number",
        .String => return "string",
        .Array => return "array",
        .Object => return "object",
    }
}

pub struct SchemaProperty {
    name: string,
    schema: *const JsonSchema,
}

pub struct JsonSchema {
    schema_type: JsonSchemaType = .Any,
    title: string = "",
    description: string = "",
    nullable: bool = false,
    properties: []const SchemaProperty = [],
    required: []const string = [],
    additional_properties: bool = true,
    items: (*const JsonSchema)? = null,
    min_items: usize? = null,
    max_items: usize? = null,
    min_length: usize? = null,
    max_length: usize? = null,
    minimum: f64? = null,
    maximum: f64? = null,
    exclusive_minimum: f64? = null,
    exclusive_maximum: f64? = null,
    format: string = "",
    enum_values: []const string = [],
    const_value: JSONValue? = null,
    default_value: JSONValue? = null,
    any_of: []const *const JsonSchema = [],
    one_of: []const *const JsonSchema = [],
    all_of: []const *const JsonSchema = [],

    pub fn toJsonValue(allocator: std.mem.Allocator): !JSONValue {
        return try schemaToJsonValue(allocator, _.*);
    }

    pub fn toJsonString(allocator: std.mem.Allocator): !string {
        let jv = try schemaToJsonValue(allocator, _.*);
        return try stringifyJson(allocator, jv);
    }

    pub fn validate(allocator: std.mem.Allocator, value: JSONValue): !ValidationResult {
        return try validateAgainstSchema(allocator, _.*, value);
    }
}

pub fn stringSchema(description: string): JsonSchema {
    return JsonSchema{ schema_type: .String, description: description };
}

pub fn numberSchema(description: string): JsonSchema {
    return JsonSchema{ schema_type: .Number, description: description };
}

pub fn integerSchema(description: string): JsonSchema {
    return JsonSchema{ schema_type: .Integer, description: description };
}

pub fn booleanSchema(description: string): JsonSchema {
    return JsonSchema{ schema_type: .Boolean, description: description };
}

pub fn nullSchema(): JsonSchema {
    return JsonSchema{ schema_type: .Null };
}

pub fn anySchema(): JsonSchema {
    return JsonSchema{ schema_type: .Any };
}

pub fn enumSchema(values: []const string, description: string): JsonSchema {
    return JsonSchema{
        schema_type: .String,
        description: description,
        enum_values: values,
    };
}

pub fn arraySchema(item_schema: *const JsonSchema, description: string): JsonSchema {
    return JsonSchema{
        schema_type: .Array,
        description: description,
        items: item_schema,
    };
}

pub fn objectSchema(
    properties: []const SchemaProperty,
    required: []const string,
    description: string
): JsonSchema {
    return JsonSchema{
        schema_type: .Object,
        description: description,
        properties: properties,
        required: required,
        additional_properties: false,
    };
}

pub fn nullableSchema(inner: JsonSchema): JsonSchema {
    return JsonSchema{
        schema_type: inner.schema_type,
        title: inner.title,
        description: inner.description,
        nullable: true,
        properties: inner.properties,
        required: inner.required,
        additional_properties: inner.additional_properties,
        items: inner.items,
        min_items: inner.min_items,
        max_items: inner.max_items,
        min_length: inner.min_length,
        max_length: inner.max_length,
        minimum: inner.minimum,
        maximum: inner.maximum,
        exclusive_minimum: inner.exclusive_minimum,
        exclusive_maximum: inner.exclusive_maximum,
        format: inner.format,
        enum_values: inner.enum_values,
        const_value: inner.const_value,
        default_value: inner.default_value,
        any_of: inner.any_of,
        one_of: inner.one_of,
        all_of: inner.all_of,
    };
}

pub struct Schema {
    json_schema: JsonSchema = JsonSchema{},
    raw_schema_json: string = "",
    has_custom_validator: bool = false,

    pub static fn fromJsonSchema(s: JsonSchema): Schema {
        return Schema{ json_schema: s };
    }

    pub static fn fromRawJson(raw_json: string): Schema {
        return Schema{ raw_schema_json: raw_json };
    }

    pub fn toJsonString(allocator: std.mem.Allocator): !string {
        if (_.raw_schema_json.len > 0) {
            return try unsafe { allocator.dupe(u8, _.raw_schema_json) };
        }
        return try _.json_schema.toJsonString(allocator);
    }

    pub fn validate(allocator: std.mem.Allocator, value: JSONValue): !ValidationResult {
        return try validateAgainstSchema(allocator, _.json_schema, value);
    }
}

pub fn jsonSchema(s: JsonSchema): Schema {
    return Schema.fromJsonSchema(s);
}

pub fn asSchema(s: Schema): Schema {
    return s;
}

pub fn schemaToJsonValue(allocator: std.mem.Allocator, s: JsonSchema): !JSONValue {
    let entries = std.ArrayListUnmanaged(JSONEntry).empty;
    errdefer entries.deinit(allocator);

    if (s.schema_type != .Any) {
        if (s.nullable) {
            let arr = try unsafe { allocator.alloc(JSONValue, 2) };
            arr[0] = JSONValue.fromString(schemaTypeName(s.schema_type));
            arr[1] = JSONValue.fromString("null");
            try entries.append(allocator, JSONEntry{ key: "type", value: JSONValue.fromArray(arr) });
        } else {
            try entries.append(allocator, JSONEntry{
                key: "type",
                value: JSONValue.fromString(schemaTypeName(s.schema_type)),
            });
        }
    }
    if (s.title.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "title", value: JSONValue.fromString(s.title) });
    }
    if (s.description.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "description", value: JSONValue.fromString(s.description) });
    }
    if (s.format.len > 0) {
        try entries.append(allocator, JSONEntry{ key: "format", value: JSONValue.fromString(s.format) });
    }
    if (s.enum_values.len > 0) {
        let arr = try unsafe { allocator.alloc(JSONValue, s.enum_values.len) };
        let i: usize = 0;
        while (i < s.enum_values.len) {
            arr[i] = JSONValue.fromString(s.enum_values[i]);
            i += 1;
        }
        try entries.append(allocator, JSONEntry{ key: "enum", value: JSONValue.fromArray(arr) });
    }
    if (cv := s.const_value) {
        try entries.append(allocator, JSONEntry{ key: "const", value: cv });
    }
    if (ml := s.min_length) {
        try entries.append(allocator, JSONEntry{ key: "minLength", value: JSONValue.fromInt(@intCast(ml)) });
    }
    if (xl := s.max_length) {
        try entries.append(allocator, JSONEntry{ key: "maxLength", value: JSONValue.fromInt(@intCast(xl)) });
    }
    if (mn := s.minimum) {
        try entries.append(allocator, JSONEntry{ key: "minimum", value: JSONValue.fromFloat(mn) });
    }
    if (mx := s.maximum) {
        try entries.append(allocator, JSONEntry{ key: "maximum", value: JSONValue.fromFloat(mx) });
    }
    if (mi := s.min_items) {
        try entries.append(allocator, JSONEntry{ key: "minItems", value: JSONValue.fromInt(@intCast(mi)) });
    }
    if (xi := s.max_items) {
        try entries.append(allocator, JSONEntry{ key: "maxItems", value: JSONValue.fromInt(@intCast(xi)) });
    }
    if (item_ptr := s.items) {
        let item_jv = try schemaToJsonValue(allocator, item_ptr.*);
        try entries.append(allocator, JSONEntry{ key: "items", value: item_jv });
    }
    if (s.properties.len > 0) {
        let prop_entries = try unsafe { allocator.alloc(JSONEntry, s.properties.len) };
        let i: usize = 0;
        while (i < s.properties.len) {
            prop_entries[i] = JSONEntry{
                key: s.properties[i].name,
                value: try schemaToJsonValue(allocator, s.properties[i].schema.*),
            };
            i += 1;
        }
        try entries.append(allocator, JSONEntry{
            key: "properties",
            value: JSONValue.fromObject(prop_entries),
        });
    }
    if (s.required.len > 0) {
        let req_arr = try unsafe { allocator.alloc(JSONValue, s.required.len) };
        let i: usize = 0;
        while (i < s.required.len) {
            req_arr[i] = JSONValue.fromString(s.required[i]);
            i += 1;
        }
        try entries.append(allocator, JSONEntry{ key: "required", value: JSONValue.fromArray(req_arr) });
    }
    if (s.schema_type == .Object) {
        try entries.append(allocator, JSONEntry{
            key: "additionalProperties",
            value: JSONValue.fromBool(s.additional_properties),
        });
    }
    if (s.any_of.len > 0) {
        let arr = try unsafe { allocator.alloc(JSONValue, s.any_of.len) };
        let i: usize = 0;
        while (i < s.any_of.len) {
            arr[i] = try schemaToJsonValue(allocator, s.any_of[i].*);
            i += 1;
        }
        try entries.append(allocator, JSONEntry{ key: "anyOf", value: JSONValue.fromArray(arr) });
    }
    if (s.one_of.len > 0) {
        let arr = try unsafe { allocator.alloc(JSONValue, s.one_of.len) };
        let i: usize = 0;
        while (i < s.one_of.len) {
            arr[i] = try schemaToJsonValue(allocator, s.one_of[i].*);
            i += 1;
        }
        try entries.append(allocator, JSONEntry{ key: "oneOf", value: JSONValue.fromArray(arr) });
    }
    return JSONValue.fromObject(try entries.toOwnedSlice(allocator));
}

// ============================================================================
// Recursive JSON Schema Validator
// ============================================================================

pub struct ValidationIssue {
    path: string = "$",
    message: string = "",
    expected: string = "",
    received: string = "",
}

pub struct ValidationResult {
    valid: bool = true,
    issues: []const ValidationIssue = [],

    pub fn formatIssues(allocator: std.mem.Allocator): !string {
        let buf = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.issues.len) {
            if (i > 0) try buf.appendSlice("; ");
            let iss = _.issues[i];
            let line = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ iss.path, iss.message });
            defer { unsafe { allocator.free(line); } }
            try buf.appendSlice(line);
            i += 1;
        }
        return try buf.toOwnedSlice();
    }
}

pub fn validateAgainstSchema(
    allocator: std.mem.Allocator,
    schema: JsonSchema,
    value: JSONValue
): !ValidationResult {
    let issues = std.ArrayListUnmanaged(ValidationIssue).empty;
    errdefer issues.deinit(allocator);
    try validateNode(allocator, schema, value, "$", &issues);
    let owned = try issues.toOwnedSlice(allocator);
    return ValidationResult{
        valid: owned.len == 0,
        issues: owned,
    };
}

fn validateNode(
    allocator: std.mem.Allocator,
    schema: JsonSchema,
    value: JSONValue,
    path: string,
    issues: *std.ArrayListUnmanaged(ValidationIssue)
)! {
    if (value.kind == .Null) {
        if (schema.nullable || schema.schema_type == .Null || schema.schema_type == .Any) {
            return;
        }
        try issues.append(allocator, ValidationIssue{
            path: path,
            message: "expected non-null value",
            expected: schemaTypeName(schema.schema_type),
            received: "null",
        });
        return;
    }

    if (cv := schema.const_value) {
        if (!jsonEqual(cv, value)) {
            try issues.append(allocator, ValidationIssue{
                path: path,
                message: "value does not match const constraint",
            });
            return;
        }
    }

    // Type check
    switch (schema.schema_type) {
        .Any => {},
        .Null => {
            if (value.kind != .Null) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected null",
                    expected: "null",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .Boolean => {
            if (value.kind != .Bool) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected boolean",
                    expected: "boolean",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .Integer => {
            if (value.kind != .Int) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected integer",
                    expected: "integer",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .Number => {
            if (!value.isNumber()) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected number",
                    expected: "number",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .String => {
            if (value.kind != .String) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected string",
                    expected: "string",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .Array => {
            if (value.kind != .Array) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected array",
                    expected: "array",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
        .Object => {
            if (value.kind != .Object) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "expected object",
                    expected: "object",
                    received: jsonKindName(value.kind),
                });
                return;
            }
        },
    }

    // String constraints
    if (value.kind == .String) {
        if (ml := schema.min_length) {
            if (value.str_val.len < ml) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "string shorter than minLength",
                });
            }
        }
        if (xl := schema.max_length) {
            if (value.str_val.len > xl) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "string longer than maxLength",
                });
            }
        }
        if (schema.enum_values.len > 0) {
            let matched: bool = false;
            for (ev of schema.enum_values) {
                if (strEq(value.str_val, ev)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "value not in allowed enum set",
                    received: value.str_val,
                });
            }
        }
        if (schema.format.len > 0) {
            if (strEq(schema.format, "email") && !containsStr(value.str_val, "@")) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "invalid email format",
                });
            } else if (strEq(schema.format, "uri") && !containsStr(value.str_val, "://")) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "invalid uri format",
                });
            }
        }
    }

    // Numeric constraints
    if (value.isNumber()) {
        let num = value.asFloat().?;
        if (mn := schema.minimum) {
            if (num < mn) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "number below minimum",
                });
            }
        }
        if (mx := schema.maximum) {
            if (num > mx) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "number above maximum",
                });
            }
        }
        if (emn := schema.exclusive_minimum) {
            if (num <= emn) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "number not greater than exclusiveMinimum",
                });
            }
        }
        if (emx := schema.exclusive_maximum) {
            if (num >= emx) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "number not less than exclusiveMaximum",
                });
            }
        }
    }

    // Array constraints
    if (value.kind == .Array) {
        if (mi := schema.min_items) {
            if (value.arr_val.len < mi) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "array has fewer items than minItems",
                });
            }
        }
        if (xi := schema.max_items) {
            if (value.arr_val.len > xi) {
                try issues.append(allocator, ValidationIssue{
                    path: path,
                    message: "array has more items than maxItems",
                });
            }
        }
        if (item_ptr := schema.items) {
            let i: usize = 0;
            while (i < value.arr_val.len) {
                let child_path = try std.fmt.allocPrint(allocator, "{s}[{d}]", .{ path, i });
                try validateNode(allocator, item_ptr.*, value.arr_val[i], child_path, issues);
                i += 1;
            }
        }
    }

    // Object constraints
    if (value.kind == .Object) {
        for (req of schema.required) {
            if (!value.hasField(req)) {
                let child_path = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ path, req });
                try issues.append(allocator, ValidationIssue{
                    path: child_path,
                    message: "missing required property",
                });
            }
        }
        for (prop of schema.properties) {
            if (fv := value.getField(prop.name)) {
                let child_path = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ path, prop.name });
                try validateNode(allocator, prop.schema.*, fv, child_path, issues);
            }
        }
        if (!schema.additional_properties && schema.properties.len > 0) {
            for (entry of value.obj_val) {
                let known: bool = false;
                for (prop of schema.properties) {
                    if (strEq(prop.name, entry.key)) {
                        known = true;
                        break;
                    }
                }
                if (!known) {
                    let child_path = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ path, entry.key });
                    try issues.append(allocator, ValidationIssue{
                        path: child_path,
                        message: "additional property not allowed",
                    });
                }
            }
        }
    }

    // Combinators
    if (schema.any_of.len > 0) {
        let matched_any: bool = false;
        for (branch of schema.any_of) {
            let sub = try validateAgainstSchema(allocator, branch.*, value);
            if (sub.valid) {
                matched_any = true;
                break;
            }
        }
        if (!matched_any) {
            try issues.append(allocator, ValidationIssue{
                path: path,
                message: "value did not match anyOf branches",
            });
        }
    }
    if (schema.all_of.len > 0) {
        for (branch of schema.all_of) {
            try validateNode(allocator, branch.*, value, path, issues);
        }
    }
}

// ============================================================================
// safeParseJSON, fixJson, parsePartialJson & repairText
// ============================================================================

pub struct SafeParseResult {
    success: bool = false,
    value: JSONValue = JSONValue.nil(),
    raw_value: JSONValue = JSONValue.nil(),
    err_info: AIError? = null,
}

pub fn safeParseJSON(
    allocator: std.mem.Allocator,
    text: string,
    schema_opt: Schema?
): !SafeParseResult {
    let parsed = parseJson(allocator, text) catch {
        let pe = try jsonParseError(allocator, text, "Invalid JSON syntax");
        return SafeParseResult{ success: false, err_info: pe };
    };
    if (s := schema_opt) {
        let vr = try s.validate(allocator, parsed);
        if (!vr.valid) {
            let msg = try vr.formatIssues(allocator);
            let ve = try typeValidationError(allocator, text, msg);
            return SafeParseResult{
                success: false,
                raw_value: parsed,
                err_info: ve,
            };
        }
    }
    return SafeParseResult{
        success: true,
        value: parsed,
        raw_value: parsed,
    };
}

pub enum PartialJsonState {
    UndefinedInput,
    SuccessfulParse,
    RepairedParse,
    FailedParse,
}

pub struct PartialJsonResult {
    value: JSONValue? = null,
    state: PartialJsonState = .UndefinedInput,
    repaired_text: string = "",
}

pub fn fixJson(allocator: std.mem.Allocator, input: string): !string {
    let trimmed = trimWhitespace(input);
    if (trimmed.len == 0) return try unsafe { allocator.dupe(u8, "") };

    let stack = std.ArrayListUnmanaged(u8).empty;
    defer stack.deinit(allocator);

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let in_string: bool = false;
    let escaped: bool = false;
    let i: usize = 0;

    while (i < trimmed.len) {
        let c = trimmed[i];
        i += 1;

        if (in_string) {
            if (escaped) {
                try out.append(allocator, c);
                escaped = false;
                continue;
            }
            if (c == '\\') {
                // If trailing backslash at very end, drop it so closing quote isn't escaped
                if (i == trimmed.len) break;
                try out.append(allocator, c);
                escaped = true;
                continue;
            }
            if (c == '"') {
                in_string = false;
                try out.append(allocator, c);
                continue;
            }
            if (c == '\n') {
                try out.appendSlice(allocator, "\\n");
                continue;
            }
            if (c == '\r') {
                try out.appendSlice(allocator, "\\r");
                continue;
            }
            if (c == '\t') {
                try out.appendSlice(allocator, "\\t");
                continue;
            }
            try out.append(allocator, c);
            continue;
        }

        if (c == '"') {
            in_string = true;
            try out.append(allocator, c);
            continue;
        }
        if (c == '{') {
            try stack.append(allocator, '}');
            try out.append(allocator, c);
            continue;
        }
        if (c == '[') {
            try stack.append(allocator, ']');
            try out.append(allocator, c);
            continue;
        }
        if (c == '}' || c == ']') {
            if (stack.items.len > 0 && stack.items[stack.items.len - 1] == c) {
                * = stack.pop();
            }
            try out.append(allocator, c);
            continue;
        }
        try out.append(allocator, c);
    }

    if (in_string) {
        try out.append(allocator, '"');
    }

    // Trim trailing whitespace
    while (out.items.len > 0) {
        let last = out.items[out.items.len - 1];
        if (last == ' ' || last == '\t' || last == '\n' || last == '\r') {
            * = out.pop();
        } else {
            break;
        }
    }

    // Complete partial literal tokens (true/false/null) or strip incomplete trailing tokens
    if (out.items.len > 0) {
        let last = out.items[out.items.len - 1];
        if (last == ',' || last == ':' || last == '-' || last == '.' || last == 'e' || last == 'E' || last == '+') {
            // If trailing colon like `{"a":`, append null
            if (last == ':') {
                try out.appendSlice(allocator, "null");
            } else if (last == ',') {
                * = out.pop();
            } else {
                // Strip incomplete number suffix
                while (out.items.len > 0) {
                    let ch = out.items[out.items.len - 1];
                    if (ch == '-' || ch == '.' || ch == 'e' || ch == 'E' || ch == '+') {
                        * = out.pop();
                    } else {
                        break;
                    }
                }
            }
        } else {
            // Check for partial `tru`, `fals`, `nul`
            let tail = out.items;
            let tok_start = tail.len;
            while (tok_start > 0) {
                let ch = tail[tok_start - 1];
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) {
                    tok_start -= 1;
                } else {
                    break;
                }
            }
            if (tok_start < tail.len) {
                let tok = tail[tok_start..];
                if (strEq(tok, "t") || strEq(tok, "tr") || strEq(tok, "tru")) {
                    out.items.len = tok_start;
                    try out.appendSlice(allocator, "true");
                } else if (strEq(tok, "f") || strEq(tok, "fa") || strEq(tok, "fal") || strEq(tok, "fals")) {
                    out.items.len = tok_start;
                    try out.appendSlice(allocator, "false");
                } else if (strEq(tok, "n") || strEq(tok, "nu") || strEq(tok, "nul")) {
                    out.items.len = tok_start;
                    try out.appendSlice(allocator, "null");
                }
            }
        }
    }

    // Handle dangling object key without `: value` (e.g. `{"a":1,"b"` -> `{"a":1}` or `{"b":null}`)
    if (stack.items.len > 0 && stack.items[stack.items.len - 1] == '}' && out.items.len >= 2 && out.items[out.items.len - 1] == '"') {
        // Scan backwards to find matching opening quote of last string
        let q_end = out.items.len - 1;
        let q_start = q_end;
        while (q_start > 0) {
            q_start -= 1;
            if (out.items[q_start] == '"' && (q_start == 0 || out.items[q_start - 1] != '\\')) {
                break;
            }
        }
        // Check non-whitespace char before opening quote
        let prev_idx = q_start;
        while (prev_idx > 0) {
            prev_idx -= 1;
            let pc = out.items[prev_idx];
            if (pc == ' ' || pc == '\t' || pc == '\n' || pc == '\r') continue;
            if (pc == '{' || pc == ',') {
                // This string was a key with no value yet
                try out.appendSlice(allocator, ":null");
            }
            break;
        }
    }

    // Close all open containers in LIFO order
    while (stack.items.len > 0) {
        let closer = stack.pop().?;
        try out.append(allocator, closer);
    }

    return try out.toOwnedSlice(allocator);
}

pub fn parsePartialJson(allocator: std.mem.Allocator, text_opt: string?): !PartialJsonResult {
    if (text_opt == null) {
        return PartialJsonResult{ value: null, state: .UndefinedInput };
    }
    let text = text_opt.?;
    if (trimWhitespace(text).len == 0) {
        return PartialJsonResult{ value: null, state: .UndefinedInput };
    }
    if (parsed := parseJson(allocator, text) catch null) {
        return PartialJsonResult{
            value: parsed,
            state: .SuccessfulParse,
            repaired_text: text,
        };
    }
    let cleaned = stripMarkdownCodeFence(text);
    if (parsed2 := parseJson(allocator, cleaned) catch null) {
        return PartialJsonResult{
            value: parsed2,
            state: .RepairedParse,
            repaired_text: cleaned,
        };
    }
    let fixed = try fixJson(allocator, cleaned);
    if (parsed3 := parseJson(allocator, fixed) catch null) {
        return PartialJsonResult{
            value: parsed3,
            state: .RepairedParse,
            repaired_text: fixed,
        };
    }
    return PartialJsonResult{
        value: null,
        state: .FailedParse,
        repaired_text: fixed,
    };
}

pub struct RepairTextResult {
    repaired: string? = null,
}

pub type RepairTextFn = fn (std.mem.Allocator, string, AIError) RepairTextResult ! anyerror;

pub fn defaultRepairJsonText(allocator: std.mem.Allocator, text: string, err_val: AIError): !RepairTextResult {
    * = err_val;
    let cleaned = stripMarkdownCodeFence(text);
    // Try extracting first {...} or [...] block if surrounded by prose
    let start_obj = std.mem.indexOfScalar(u8, cleaned, '{');
    let start_arr = std.mem.indexOfScalar(u8, cleaned, '[');
    let candidate = cleaned;
    if (so := start_obj) {
        if (sa := start_arr) {
            candidate = if (so < sa) cleaned[so..] else cleaned[sa..];
        } else {
            candidate = cleaned[so..];
        }
    } else if (sa := start_arr) {
        candidate = cleaned[sa..];
    }
    let fixed = try fixJson(allocator, candidate);
    if (fixed.len == 0) return RepairTextResult{ repaired: null };
    if ((parseJson(allocator, fixed) catch null) != null) {
        return RepairTextResult{ repaired: fixed };
    }
    return RepairTextResult{ repaired: null };
}
