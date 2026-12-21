// JSON Schema Compiler: Draft-7/2020-12 Parser, OpenAI Strict-Mode Transformer,
// Schema Compatibility Checker & Sample JSON Generator
// (Extends schema.cp for full provider-utils structured-output compatibility).

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { JsonSchema, JsonSchemaType, SchemaProperty, schemaTypeName } from "./schema.cp";
const std = @import("std");

// ============================================================================
// Parse JSON Schema from JSONValue -> JsonSchema AST
// ============================================================================

pub fn parseJsonSchemaFromValue(allocator: std.mem.Allocator, jv: JSONValue): !JsonSchema {
    if (jv.kind != .Object) return JsonSchema{ schema_type: .Any };

    let s = JsonSchema{};
    if (t := jv.getField("type")) {
        if (ts := t.asString()) {
            s.schema_type = parseSchemaTypeStr(ts);
        } else if (arr := t.asArray()) {
            for (el of arr) {
                if (es := el.asString()) {
                    if (strEq(es, "null")) {
                        s.nullable = true;
                    } else {
                        s.schema_type = parseSchemaTypeStr(es);
                    }
                }
            }
        }
    }
    if (title := jv.getStringField("title")) s.title = title;
    if (desc := jv.getStringField("description")) s.description = desc;
    if (fmt := jv.getStringField("format")) s.format = fmt;
    if (ap := jv.getBoolField("additionalProperties")) s.additional_properties = ap;
    if (mn := jv.getFloatField("minimum")) s.minimum = mn;
    if (mx := jv.getFloatField("maximum")) s.maximum = mx;
    if (emn := jv.getFloatField("exclusiveMinimum")) s.exclusive_minimum = emn;
    if (emx := jv.getFloatField("exclusiveMaximum")) s.exclusive_maximum = emx;
    if (ml := jv.getIntField("minLength")) {
        if (ml >= 0) s.min_length = @intCast(ml);
    }
    if (xl := jv.getIntField("maxLength")) {
        if (xl >= 0) s.max_length = @intCast(xl);
    }
    if (mi := jv.getIntField("minItems")) {
        if (mi >= 0) s.min_items = @intCast(mi);
    }
    if (xi := jv.getIntField("maxItems")) {
        if (xi >= 0) s.max_items = @intCast(xi);
    }
    if (cv := jv.getField("const")) s.const_value = cv;
    if (dv := jv.getField("default")) s.default_value = dv;

    if (enum_jv := jv.getField("enum")) {
        if (arr := enum_jv.asArray()) {
            let vals = std.ArrayListUnmanaged(string).empty;
            for (el of arr) {
                if (es := el.asString()) try vals.append(allocator, es);
            }
            s.enum_values = try vals.toOwnedSlice(allocator);
        }
    }

    if (req_jv := jv.getField("required")) {
        if (arr := req_jv.asArray()) {
            let reqs = std.ArrayListUnmanaged(string).empty;
            for (el of arr) {
                if (es := el.asString()) try reqs.append(allocator, es);
            }
            s.required = try reqs.toOwnedSlice(allocator);
        }
    }

    if (items_jv := jv.getField("items")) {
        let item_ptr = try unsafe { allocator.create(JsonSchema) };
        item_ptr.* = try parseJsonSchemaFromValue(allocator, items_jv);
        s.items = item_ptr;
    }

    if (props_jv := jv.getField("properties")) {
        if (entries := props_jv.asObject()) {
            let props = try unsafe { allocator.alloc(SchemaProperty, entries.len) };
            let i: usize = 0;
            while (i < entries.len) {
                let child_ptr = try unsafe { allocator.create(JsonSchema) };
                child_ptr.* = try parseJsonSchemaFromValue(allocator, entries[i].value);
                props[i] = SchemaProperty{
                    name: entries[i].key,
                    schema: child_ptr,
                };
                i += 1;
            }
            s.properties = props;
        }
    }

    return s;
}

pub fn parseJsonSchemaString(allocator: std.mem.Allocator, raw: string): !JsonSchema {
    let jv = try parseJson(allocator, raw);
    return try parseJsonSchemaFromValue(allocator, jv);
}

fn parseSchemaTypeStr(s: string): JsonSchemaType {
    if (strEq(s, "string")) return .String;
    if (strEq(s, "number")) return .Number;
    if (strEq(s, "integer")) return .Integer;
    if (strEq(s, "boolean")) return .Boolean;
    if (strEq(s, "array")) return .Array;
    if (strEq(s, "object")) return .Object;
    if (strEq(s, "null")) return .Null;
    return .Any;
}

// ============================================================================
// OpenAI Strict-Mode Schema Transformer
// (Enforces additionalProperties: false, all properties required, optional -> nullable)
// ============================================================================

pub fn toOpenAIStrictSchema(allocator: std.mem.Allocator, schema: JsonSchema): !JsonSchema {
    let out = JsonSchema{
        schema_type: schema.schema_type,
        title: schema.title,
        description: schema.description,
        nullable: schema.nullable,
        properties: schema.properties,
        required: schema.required,
        additional_properties: schema.additional_properties,
        items: schema.items,
        min_items: schema.min_items,
        max_items: schema.max_items,
        min_length: schema.min_length,
        max_length: schema.max_length,
        minimum: schema.minimum,
        maximum: schema.maximum,
        exclusive_minimum: schema.exclusive_minimum,
        exclusive_maximum: schema.exclusive_maximum,
        format: schema.format,
        enum_values: schema.enum_values,
        const_value: schema.const_value,
        default_value: schema.default_value,
        any_of: schema.any_of,
        one_of: schema.one_of,
        all_of: schema.all_of,
    };
    if (out.schema_type == .Object) {
        out.additional_properties = false;
        if (out.properties.len > 0) {
            let new_props = try unsafe { allocator.alloc(SchemaProperty, out.properties.len) };
            let all_req = try unsafe { allocator.alloc(string, out.properties.len) };
            let i: usize = 0;
            while (i < out.properties.len) {
                let prop = out.properties[i];
                let was_req = isNameInList(out.required, prop.name);
                let child = try toOpenAIStrictSchema(allocator, prop.schema.*);
                if (!was_req) child.nullable = true;
                let ptr = try unsafe { allocator.create(JsonSchema) };
                ptr.* = child;
                new_props[i] = SchemaProperty{ name: prop.name, schema: ptr };
                all_req[i] = prop.name;
                i += 1;
            }
            out.properties = new_props;
            out.required = all_req;
        }
    } else if (out.schema_type == .Array) {
        if (item_ptr := out.items) {
            let child = try toOpenAIStrictSchema(allocator, item_ptr.*);
            let ptr = try unsafe { allocator.create(JsonSchema) };
            ptr.* = child;
            out.items = ptr;
        }
    }
    return out;
}

fn isNameInList(list: []const string, target: string): bool {
    for (item of list) {
        if (strEq(item, target)) return true;
    }
    return false;
}

// ============================================================================
// Sample JSON Value Generator from JsonSchema (for Mock / Tool Input Examples)
// ============================================================================

pub fn generateSampleFromSchema(allocator: std.mem.Allocator, schema: JsonSchema): !JSONValue {
    if (dv := schema.default_value) return dv;
    if (cv := schema.const_value) return cv;
    if (schema.enum_values.len > 0) return JSONValue.fromString(schema.enum_values[0]);

    switch (schema.schema_type) {
        .Null => return JSONValue.nil(),
        .Boolean => return JSONValue.fromBool(true),
        .Integer => {
            if (mn := schema.minimum) return JSONValue.fromInt(@intFromFloat(mn));
            return JSONValue.fromInt(0);
        },
        .Number => {
            if (mn := schema.minimum) return JSONValue.fromFloat(mn);
            return JSONValue.fromFloat(0.0);
        },
        .String => {
            if (strEq(schema.format, "email")) return JSONValue.fromString("user@example.com");
            if (strEq(schema.format, "uri")) return JSONValue.fromString("https://example.com");
            if (strEq(schema.format, "date")) return JSONValue.fromString("2026-01-01");
            return JSONValue.fromString("example");
        },
        .Array => {
            if (item_ptr := schema.items) {
                let arr = try unsafe { allocator.alloc(JSONValue, 1) };
                arr[0] = try generateSampleFromSchema(allocator, item_ptr.*);
                return JSONValue.fromArray(arr);
            }
            return JSONValue.fromArray([]);
        },
        .Object => {
            let entries = try unsafe { allocator.alloc(JSONEntry, schema.properties.len) };
            let i: usize = 0;
            while (i < schema.properties.len) {
                entries[i] = JSONEntry{
                    key: schema.properties[i].name,
                    value: try generateSampleFromSchema(allocator, schema.properties[i].schema.*),
                };
                i += 1;
            }
            return JSONValue.fromObject(entries);
        },
        .Any => return JSONValue.nil(),
    }
}
