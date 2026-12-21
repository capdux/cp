import { strEq, startsWith } from "cap:ascii";
import { JsonKind, JsonValue, JsonEntry, parseJsonValue } from "./value.cp";
const std = @import("std");

pub enum SchemaType {
    any_type,
    string_type,
    number_type,
    integer_type,
    boolean_type,
    null_type,
    object_type,
    array_type,
    multi_type,
}

pub enum SchemaFormat {
    none,
    date_time,
    date,
    time,
    unsafe_str,
    email,
    uri,
    uuid,
    ipv4,
    ipv6,
    regex,
}

pub struct SchemaProperty {
    pub name: []const u8,
    pub schema: *const SchemaNode,
}

pub struct PatternProperty {
    pub pattern: []const u8,
    pub schema: *const SchemaNode,
}

pub struct SchemaDef {
    pub name: []const u8,
    pub schema: *const SchemaNode,
}

pub struct SchemaNode {
    pub id: []const u8 = "",
    pub title: []const u8 = "",
    pub description: []const u8 = "",
    pub kind: SchemaType = SchemaType.any_type,
    pub multi_types: []const SchemaType = &.{},
    pub nullable: bool = false,
    pub format: SchemaFormat = SchemaFormat.none,
    pub default_val: JsonValue? = null,
    pub const_val: JsonValue? = null,
    pub enum_vals: []const JsonValue = &.{},
    pub properties: []const SchemaProperty = &.{},
    pub required: []const []const u8 = &.{},
    pub allow_additional_properties: bool = false,
    pub additional_properties_schema: (*const SchemaNode)? = null,
    pub pattern_properties: []const PatternProperty = &.{},
    pub items: (*const SchemaNode)? = null,
    pub tuple_items: []const *const SchemaNode = &.{},
    pub allow_additional_items: bool = true,
    pub any_of: []const *const SchemaNode = &.{},
    pub one_of: []const *const SchemaNode = &.{},
    pub all_of: []const *const SchemaNode = &.{},
    pub not_schema: (*const SchemaNode)? = null,
    pub if_schema: (*const SchemaNode)? = null,
    pub then_schema: (*const SchemaNode)? = null,
    pub else_schema: (*const SchemaNode)? = null,
    pub ref: []const u8 = "",
    pub definitions: []const SchemaDef = &.{},
    pub min_length: usize? = null,
    pub max_length: usize? = null,
    pub minimum: f64? = null,
    pub maximum: f64? = null,
    pub exclusive_minimum: f64? = null,
    pub exclusive_maximum: f64? = null,
    pub multiple_of: f64? = null,
    pub min_items: usize? = null,
    pub max_items: usize? = null,
    pub min_properties: usize? = null,
    pub max_properties: usize? = null,
    pub pattern: []const u8 = "",

    pub fn isRequired(prop_name: []const u8): bool {
        for (r of _.required) {
            if (strEq(r, prop_name)) return true;
        }
        return false;
    }

    pub fn findProperty(prop_name: []const u8): (*const SchemaNode)? {
        for (p of _.properties) {
            if (strEq(p.name, prop_name)) return p.schema;
        }
        return null;
    }

    pub fn findDefinition(def_name: []const u8): (*const SchemaNode)? {
        for (d of _.definitions) {
            if (strEq(d.name, def_name)) return d.schema;
        }
        return null;
    }
}

pub fn parseTypeName(s: []const u8): SchemaType {
    if (strEq(s, "string")) return SchemaType.string_type;
    if (strEq(s, "number")) return SchemaType.number_type;
    if (strEq(s, "integer")) return SchemaType.integer_type;
    if (strEq(s, "boolean")) return SchemaType.boolean_type;
    if (strEq(s, "null")) return SchemaType.null_type;
    if (strEq(s, "object")) return SchemaType.object_type;
    if (strEq(s, "array")) return SchemaType.array_type;
    return SchemaType.any_type;
}

pub fn parseFormatName(s: []const u8): SchemaFormat {
    if (strEq(s, "date-time")) return SchemaFormat.date_time;
    if (strEq(s, "date")) return SchemaFormat.date;
    if (strEq(s, "time")) return SchemaFormat.time;
    if (strEq(s, "unsafe")) return SchemaFormat.unsafe_str;
    if (strEq(s, "email")) return SchemaFormat.email;
    if (strEq(s, "uri")) return SchemaFormat.uri;
    if (strEq(s, "uuid")) return SchemaFormat.uuid;
    if (strEq(s, "ipv4")) return SchemaFormat.ipv4;
    if (strEq(s, "ipv6")) return SchemaFormat.ipv6;
    if (strEq(s, "regex")) return SchemaFormat.regex;
    return SchemaFormat.none;
}

pub fn parseSchemaFromValue(alloc: std.mem.Allocator, jv: JsonValue): !*SchemaNode {
    let node = try unsafe { alloc.create(SchemaNode) };
    node.* = SchemaNode{};
    if (jv.kind != JsonKind.object_val) return node;

    if (v := jv.getField("$id")) {
        if (v.kind == JsonKind.str_val) node.id = v.str_v;
    }
    if (v := jv.getField("title")) {
        if (v.kind == JsonKind.str_val) node.title = v.str_v;
    }
    if (v := jv.getField("description")) {
        if (v.kind == JsonKind.str_val) node.description = v.str_v;
    }
    if (v := jv.getField("$ref")) {
        if (v.kind == JsonKind.str_val) node.ref = v.str_v;
    }
    if (v := jv.getField("type")) {
        if (v.kind == JsonKind.str_val) {
            node.kind = parseTypeName(v.str_v);
        } else if (v.kind == JsonKind.array_val) {
            node.kind = SchemaType.multi_type;
            let mts: std.ArrayList(SchemaType) = .empty;
            for (elem of v.arr_v) {
                if (elem.kind == JsonKind.str_val) {
                    try mts.append(alloc, parseTypeName(elem.str_v));
                }
            }
            node.multi_types = try mts.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("nullable")) {
        if (v.kind == JsonKind.bool_val) node.nullable = v.bool_v;
    }
    if (v := jv.getField("format")) {
        if (v.kind == JsonKind.str_val) node.format = parseFormatName(v.str_v);
    }
    if (v := jv.getField("default")) {
        node.default_val = v;
    }
    if (v := jv.getField("const")) {
        node.const_val = v;
    }
    if (v := jv.getField("enum")) {
        if (v.kind == JsonKind.array_val) node.enum_vals = v.arr_v;
    }
    if (v := jv.getField("pattern")) {
        if (v.kind == JsonKind.str_val) node.pattern = v.str_v;
    }
    if (v := jv.getField("minLength")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.min_length = @intCast(v.int_v);
    }
    if (v := jv.getField("maxLength")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.max_length = @intCast(v.int_v);
    }
    if (v := jv.getField("minimum")) {
        if (v.kind == JsonKind.int_val) node.minimum = @floatFromInt(v.int_v)
        else if (v.kind == JsonKind.float_val) node.minimum = v.float_v;
    }
    if (v := jv.getField("maximum")) {
        if (v.kind == JsonKind.int_val) node.maximum = @floatFromInt(v.int_v)
        else if (v.kind == JsonKind.float_val) node.maximum = v.float_v;
    }
    if (v := jv.getField("exclusiveMinimum")) {
        if (v.kind == JsonKind.int_val) node.exclusive_minimum = @floatFromInt(v.int_v)
        else if (v.kind == JsonKind.float_val) node.exclusive_minimum = v.float_v;
    }
    if (v := jv.getField("exclusiveMaximum")) {
        if (v.kind == JsonKind.int_val) node.exclusive_maximum = @floatFromInt(v.int_v)
        else if (v.kind == JsonKind.float_val) node.exclusive_maximum = v.float_v;
    }
    if (v := jv.getField("multipleOf")) {
        if (v.kind == JsonKind.int_val) node.multiple_of = @floatFromInt(v.int_v)
        else if (v.kind == JsonKind.float_val) node.multiple_of = v.float_v;
    }
    if (v := jv.getField("minItems")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.min_items = @intCast(v.int_v);
    }
    if (v := jv.getField("maxItems")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.max_items = @intCast(v.int_v);
    }
    if (v := jv.getField("minProperties")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.min_properties = @intCast(v.int_v);
    }
    if (v := jv.getField("maxProperties")) {
        if (v.kind == JsonKind.int_val and v.int_v >= 0) node.max_properties = @intCast(v.int_v);
    }

    if (v := jv.getField("properties")) {
        if (v.kind == JsonKind.object_val) {
            if (node.kind == SchemaType.any_type) node.kind = SchemaType.object_type;
            let props: std.ArrayList(SchemaProperty) = .empty;
            for (e of v.obj_v) {
                const child_s = try parseSchemaFromValue(alloc, e.value);
                try props.append(alloc, SchemaProperty{ .name = e.key, .schema = child_s });
            }
            node.properties = try props.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("required")) {
        if (v.kind == JsonKind.array_val) {
            let reqs: std.ArrayList([]const u8) = .empty;
            for (item of v.arr_v) {
                if (item.kind == JsonKind.str_val) try reqs.append(alloc, item.str_v);
            }
            node.required = try reqs.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("additionalProperties")) {
        if (v.kind == JsonKind.bool_val) {
            node.allow_additional_properties = v.bool_v;
        } else if (v.kind == JsonKind.object_val) {
            node.allow_additional_properties = true;
            node.additional_properties_schema = try parseSchemaFromValue(alloc, v);
        }
    }
    if (v := jv.getField("patternProperties")) {
        if (v.kind == JsonKind.object_val) {
            let pps: std.ArrayList(PatternProperty) = .empty;
            for (e of v.obj_v) {
                const ps = try parseSchemaFromValue(alloc, e.value);
                try pps.append(alloc, PatternProperty{ .pattern = e.key, .schema = ps });
            }
            node.pattern_properties = try pps.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("items")) {
        if (v.kind == JsonKind.object_val) {
            node.items = try parseSchemaFromValue(alloc, v);
        } else if (v.kind == JsonKind.array_val) {
            let tlist: std.ArrayList(*const SchemaNode) = .empty;
            for (item of v.arr_v) {
                try tlist.append(alloc, try parseSchemaFromValue(alloc, item));
            }
            node.tuple_items = try tlist.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("additionalItems")) {
        if (v.kind == JsonKind.bool_val) node.allow_additional_items = v.bool_v;
    }
    if (v := jv.getField("anyOf")) {
        if (v.kind == JsonKind.array_val) {
            let list: std.ArrayList(*const SchemaNode) = .empty;
            for (item of v.arr_v) try list.append(alloc, try parseSchemaFromValue(alloc, item));
            node.any_of = try list.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("oneOf")) {
        if (v.kind == JsonKind.array_val) {
            let list: std.ArrayList(*const SchemaNode) = .empty;
            for (item of v.arr_v) try list.append(alloc, try parseSchemaFromValue(alloc, item));
            node.one_of = try list.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("allOf")) {
        if (v.kind == JsonKind.array_val) {
            let list: std.ArrayList(*const SchemaNode) = .empty;
            for (item of v.arr_v) try list.append(alloc, try parseSchemaFromValue(alloc, item));
            node.all_of = try list.toOwnedSlice(alloc);
        }
    }
    if (v := jv.getField("not")) {
        if (v.kind == JsonKind.object_val) node.not_schema = try parseSchemaFromValue(alloc, v);
    }
    if (v := jv.getField("if")) {
        if (v.kind == JsonKind.object_val) node.if_schema = try parseSchemaFromValue(alloc, v);
    }
    if (v := jv.getField("then")) {
        if (v.kind == JsonKind.object_val) node.then_schema = try parseSchemaFromValue(alloc, v);
    }
    if (v := jv.getField("else")) {
        if (v.kind == JsonKind.object_val) node.else_schema = try parseSchemaFromValue(alloc, v);
    }

    let defs: std.ArrayList(SchemaDef) = .empty;
    if (v := jv.getField("definitions")) {
        if (v.kind == JsonKind.object_val) {
            for (e of v.obj_v) {
                try defs.append(alloc, SchemaDef{ .name = e.key, .schema = try parseSchemaFromValue(alloc, e.value) });
            }
        }
    }
    if (v := jv.getField("$defs")) {
        if (v.kind == JsonKind.object_val) {
            for (e of v.obj_v) {
                try defs.append(alloc, SchemaDef{ .name = e.key, .schema = try parseSchemaFromValue(alloc, e.value) });
            }
        }
    }
    if (defs.items.len > 0) node.definitions = try defs.toOwnedSlice(alloc);

    return node;
}

pub fn parseSchemaJson(alloc: std.mem.Allocator, json_src: []const u8): !*SchemaNode {
    const jv = try parseJsonValue(alloc, json_src);
    return parseSchemaFromValue(alloc, jv);
}

pub struct ExternalSchemaEntry {
    pub id: []const u8,
    pub schema: *const SchemaNode,
}

pub struct RefResolver {
    pub root: *const SchemaNode,
    pub externals: []const ExternalSchemaEntry = &.{},

    pub static fn init(root: *const SchemaNode, externals: []const ExternalSchemaEntry): RefResolver {
        return RefResolver{ .root = root, .externals = externals };
    }

    pub fn resolve(ref_str: []const u8): (*const SchemaNode)? {
        if (strEq(ref_str, "#")) return _.root;
        if (startsWith(ref_str, "#/definitions/")) {
            return _.root.findDefinition(ref_str[14..]);
        }
        if (startsWith(ref_str, "#/$defs/")) {
            return _.root.findDefinition(ref_str[8..]);
        }
        if (startsWith(ref_str, "#/properties/")) {
            return _.root.findProperty(ref_str[13..]);
        }
        const hash = std.mem.indexOfScalar(u8, ref_str, '#');
        const ext_id = if (hash != null) ref_str[0..hash.?] else ref_str;
        const frag = if (hash != null) ref_str[hash.?..] else "";
        for (ext of _.externals) {
            if (strEq(ext.id, ext_id)) {
                if (frag.len == 0 or strEq(frag, "#")) return ext.schema;
                if (startsWith(frag, "#/definitions/")) return ext.schema.findDefinition(frag[14..]);
                if (startsWith(frag, "#/$defs/")) return ext.schema.findDefinition(frag[8..]);
                if (startsWith(frag, "#/properties/")) return ext.schema.findProperty(frag[13..]);
            }
        }
        return null;
    }
}

pub fn mergeSchemas(alloc: std.mem.Allocator, base: *const SchemaNode, extra: *const SchemaNode): !*SchemaNode {
    let out = try unsafe { alloc.create(SchemaNode) };
    out.* = base.*;
    if (out.kind == SchemaType.any_type and extra.kind != SchemaType.any_type) out.kind = extra.kind;
    if (extra.nullable) out.nullable = true;
    if (out.format == SchemaFormat.none and extra.format != SchemaFormat.none) out.format = extra.format;
    if (extra.allow_additional_properties) out.allow_additional_properties = true;
    if (extra.additional_properties_schema != null) out.additional_properties_schema = extra.additional_properties_schema;

    let props: std.ArrayList(SchemaProperty) = .empty;
    for (p of base.properties) try props.append(alloc, p);
    for (p of extra.properties) {
        let found = false;
        for (i of 0..props.items.len) {
            const ui: usize = @intCast(i);
            if (strEq(props.items[ui].name, p.name)) {
                props.items[ui].schema = p.schema;
                found = true;
                break;
            }
        }
        if (!found) try props.append(alloc, p);
    }
    out.properties = try props.toOwnedSlice(alloc);

    let reqs: std.ArrayList([]const u8) = .empty;
    for (r of base.required) try reqs.append(alloc, r);
    for (r of extra.required) {
        let dup = false;
        for (existing of reqs.items) {
            if (strEq(existing, r)) { dup = true; break; }
        }
        if (!dup) try reqs.append(alloc, r);
    }
    out.required = try reqs.toOwnedSlice(alloc);
    return out;
}
