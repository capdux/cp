// Implements OneOfBuilder, AllOfBuilder, AnyOfBuilder, empty() schema,
// and complete recursive JSON serialization for all OpenAPI Schema types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/schema.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Extensions, JsonWriter, jsonNull } from "./extensions.cp";
import {
    SchemaType,
    Discriminator,
    AdditionalProperties,
    ArrayItems,
    Object,
    Array,
    OneOf,
    AllOf,
    AnyOf,
    Schema,
    RefOrSchema,
} from "./schema_types.cp";
import { ObjectBuilder, ArrayBuilder } from "./schema_object.cp";

// ============================================================================
// empty() Helper
// ============================================================================

/// Create an empty `Schema` that serializes to `{"default":null}` (used for unit types).
pub fn empty(): Schema {
    return ObjectBuilder.new()
        .schemaType(SchemaType.any())
        .defaultVal(jsonNull())
        .toSchema();
}

// ============================================================================
// OneOfBuilder
// ============================================================================

/// Fluent builder for constructing OpenAPI `OneOf` composite schemas.
pub struct OneOfBuilder {
    pub inner: OneOf = OneOf.new(),

    pub static fn new(): OneOfBuilder {
        return OneOfBuilder { inner: OneOf.new() };
    }

    /// Add a schema or `$ref` item to `oneOf`.
    pub fn item(alloc: std.mem.Allocator, component: RefOrSchema): !OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        try next.inner.items.append(alloc, component);
        return next;
    }

    pub fn schemaType(st: SchemaType): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.schema_type = st;
        return next;
    }

    pub fn title(val: ([]const u8)?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.title = val;
        return next;
    }

    pub fn description(val: ([]const u8)?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn defaultVal(val: JsonValue?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.default_val = val;
        return next;
    }

    pub fn example(val: JsonValue?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn examples(alloc: std.mem.Allocator, values: []const JsonValue): !OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.examples.clearRetainingCapacity();
        for (v of values) {
            try next.inner.examples.append(alloc, v);
        }
        return next;
    }

    pub fn discriminator(val: Discriminator?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.discriminator = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn readOnly(val: bool): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.read_only = val;
        return next;
    }

    pub fn writeOnly(val: bool): OneOfBuilder {
        let next = OneOfBuilder { inner: _.inner };
        next.inner.write_only = val;
        return next;
    }

    pub fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder {
        const arr = try Array.new(alloc, _.toRefOr());
        return ArrayBuilder { inner: arr };
    }

    pub fn build(): OneOf {
        return _.inner;
    }

    pub fn toSchema(): Schema {
        return Schema.fromOneOf(_.inner);
    }

    pub fn toRefOr(): RefOrSchema {
        return RefOrSchema.fromOneOf(_.inner);
    }
}

// ============================================================================
// AllOfBuilder
// ============================================================================

/// Fluent builder for constructing OpenAPI `AllOf` composite schemas.
pub struct AllOfBuilder {
    pub inner: AllOf = AllOf.new(),

    pub static fn new(): AllOfBuilder {
        return AllOfBuilder { inner: AllOf.new() };
    }

    /// Add a schema or `$ref` item to `allOf`.
    pub fn item(alloc: std.mem.Allocator, component: RefOrSchema): !AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        try next.inner.items.append(alloc, component);
        return next;
    }

    pub fn schemaType(st: SchemaType): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.schema_type = st;
        return next;
    }

    pub fn title(val: ([]const u8)?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.title = val;
        return next;
    }

    pub fn description(val: ([]const u8)?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn defaultVal(val: JsonValue?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.default_val = val;
        return next;
    }

    pub fn example(val: JsonValue?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn examples(alloc: std.mem.Allocator, values: []const JsonValue): !AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.examples.clearRetainingCapacity();
        for (v of values) {
            try next.inner.examples.append(alloc, v);
        }
        return next;
    }

    pub fn discriminator(val: Discriminator?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.discriminator = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): AllOfBuilder {
        let next = AllOfBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder {
        const arr = try Array.new(alloc, _.toRefOr());
        return ArrayBuilder { inner: arr };
    }

    pub fn build(): AllOf {
        return _.inner;
    }

    pub fn toSchema(): Schema {
        return Schema.fromAllOf(_.inner);
    }

    pub fn toRefOr(): RefOrSchema {
        return RefOrSchema.fromAllOf(_.inner);
    }
}

// ============================================================================
// AnyOfBuilder
// ============================================================================

/// Fluent builder for constructing OpenAPI `AnyOf` composite schemas.
pub struct AnyOfBuilder {
    pub inner: AnyOf = AnyOf.new(),

    pub static fn new(): AnyOfBuilder {
        return AnyOfBuilder { inner: AnyOf.new() };
    }

    /// Add a schema or `$ref` item to `anyOf`.
    pub fn item(alloc: std.mem.Allocator, component: RefOrSchema): !AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        try next.inner.items.append(alloc, component);
        return next;
    }

    pub fn schemaType(st: SchemaType): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.schema_type = st;
        return next;
    }

    pub fn description(val: ([]const u8)?): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn defaultVal(val: JsonValue?): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.default_val = val;
        return next;
    }

    pub fn example(val: JsonValue?): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn examples(alloc: std.mem.Allocator, values: []const JsonValue): !AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.examples.clearRetainingCapacity();
        for (v of values) {
            try next.inner.examples.append(alloc, v);
        }
        return next;
    }

    pub fn discriminator(val: Discriminator?): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.discriminator = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): AnyOfBuilder {
        let next = AnyOfBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder {
        const arr = try Array.new(alloc, _.toRefOr());
        return ArrayBuilder { inner: arr };
    }

    pub fn build(): AnyOf {
        return _.inner;
    }

    pub fn toSchema(): Schema {
        return Schema.fromAnyOf(_.inner);
    }

    pub fn toRefOr(): RefOrSchema {
        return RefOrSchema.fromAnyOf(_.inner);
    }
}

// ============================================================================
// Recursive JSON Serialization for Schema, Object, Array, OneOf, AllOf, AnyOf
// ============================================================================

/// Write an `AdditionalProperties` value into a `JsonWriter`.
pub fn writeAdditionalPropertiesJson(w: *JsonWriter, ap: AdditionalProperties): !void {
    switch (ap.kind) {
        .FreeForm => try w.writeBool(ap.free_form),
        .RefOr => {
            if (ptr := ap.ref_or) {
                try writeRefOrSchemaJson(w, ptr.*);
            } else {
                try w.writeBool(true);
            }
        },
    }
}

/// Write an `ArrayItems` value into a `JsonWriter`.
pub fn writeArrayItemsJson(w: *JsonWriter, items: ArrayItems): !void {
    switch (items.kind) {
        .False => try w.writeBool(false),
        .RefOrSchema => {
            if (ptr := items.schema) {
                try writeRefOrSchemaJson(w, ptr.*);
            } else {
                try w.beginObject();
                try w.endObject(false);
            }
        },
    }
}

/// Write an `Object` schema into a `JsonWriter`.
pub fn writeObjectJson(w: *JsonWriter, obj: Object): !void {
    try w.beginObject();
    let first = true;
    if (!obj.schema_type.isAnyValue()) {
        try w.writeFieldKey(&first, "type");
        try obj.schema_type.writeJson(w);
    }
    try w.writeOptStringField(&first, "title", obj.title);
    if (fmt_val := obj.format) {
        try w.writeFieldKey(&first, "format");
        try w.writeString(fmt_val.asStr());
    }
    try w.writeOptStringField(&first, "description", obj.description);
    try w.writeOptJsonValueField(&first, "default", obj.default_val);
    if (obj.has_enum_values) {
        try w.writeFieldKey(&first, "enum");
        try w.beginArray();
        let ef = true;
        for (ev of obj.enum_values.items) {
            try w.writeArraySep(&ef);
            try w.writeJsonValue(ev);
        }
        try w.endArray(!ef);
    }
    if (obj.required.items.len > 0) {
        try w.writeFieldKey(&first, "required");
        try w.writeStringSlice(obj.required.items);
    }
    if (obj.properties.items.len > 0) {
        try w.writeFieldKey(&first, "properties");
        try w.beginObject();
        let pf = true;
        for (prop of obj.properties.items) {
            try w.writeFieldKey(&pf, prop.name);
            try writeRefOrSchemaJson(w, prop.schema);
        }
        try w.endObject(!pf);
    }
    if (ap := obj.additional_properties) {
        try w.writeFieldKey(&first, "additionalProperties");
        try writeAdditionalPropertiesJson(w, ap.*);
    }
    if (pn := obj.property_names) {
        try w.writeFieldKey(&first, "propertyNames");
        try writeSchemaJson(w, pn.*);
    }
    if (dep := obj.deprecated) {
        try w.writeFieldKey(&first, "deprecated");
        try w.writeBool(dep.asBool());
    }
    try w.writeOptJsonValueField(&first, "example", obj.example);
    if (obj.examples.items.len > 0) {
        try w.writeFieldKey(&first, "examples");
        try w.beginArray();
        let exf = true;
        for (ex of obj.examples.items) {
            try w.writeArraySep(&exf);
            try w.writeJsonValue(ex);
        }
        try w.endArray(!exf);
    }
    try w.writeOptBoolField(&first, "writeOnly", obj.write_only);
    try w.writeOptBoolField(&first, "readOnly", obj.read_only);
    if (x := obj.xml) {
        try w.writeFieldKey(&first, "xml");
        try x.writeJson(w);
    }
    if (n := obj.multiple_of) {
        try w.writeFieldKey(&first, "multipleOf");
        try n.writeJson(w);
    }
    if (n := obj.maximum) {
        try w.writeFieldKey(&first, "maximum");
        try n.writeJson(w);
    }
    if (n := obj.minimum) {
        try w.writeFieldKey(&first, "minimum");
        try n.writeJson(w);
    }
    if (n := obj.exclusive_maximum) {
        try w.writeFieldKey(&first, "exclusiveMaximum");
        try n.writeJson(w);
    }
    if (n := obj.exclusive_minimum) {
        try w.writeFieldKey(&first, "exclusiveMinimum");
        try n.writeJson(w);
    }
    try w.writeOptUsizeField(&first, "maxLength", obj.max_length);
    try w.writeOptUsizeField(&first, "minLength", obj.min_length);
    try w.writeOptStringField(&first, "pattern", obj.pattern);
    try w.writeOptUsizeField(&first, "maxProperties", obj.max_properties);
    try w.writeOptUsizeField(&first, "minProperties", obj.min_properties);
    if (ext := obj.extensions) {
        try ext.writeFlattenedJson(w, &first);
    }
    try w.writeNonEmptyStringField(&first, "contentEncoding", obj.content_encoding);
    try w.writeNonEmptyStringField(&first, "contentMediaType", obj.content_media_type);
    if (cs := obj.content_schema) {
        try w.writeFieldKey(&first, "contentSchema");
        try writeRefOrSchemaJson(w, cs.*);
    }
    try w.endObject(!first);
}

/// Write an `Array` schema into a `JsonWriter`.
pub fn writeArrayJson(w: *JsonWriter, arr: Array): !void {
    try w.beginObject();
    let first = true;
    try w.writeFieldKey(&first, "type");
    try arr.schema_type.writeJson(w);
    try w.writeOptStringField(&first, "title", arr.title);
    try w.writeFieldKey(&first, "items");
    try writeArrayItemsJson(w, arr.items);
    if (arr.prefix_items.items.len > 0) {
        try w.writeFieldKey(&first, "prefixItems");
        try w.beginArray();
        let pf = true;
        for (pi of arr.prefix_items.items) {
            try w.writeArraySep(&pf);
            try writeSchemaJson(w, pi);
        }
        try w.endArray(!pf);
    }
    try w.writeOptStringField(&first, "description", arr.description);
    if (dep := arr.deprecated) {
        try w.writeFieldKey(&first, "deprecated");
        try w.writeBool(dep.asBool());
    }
    try w.writeOptJsonValueField(&first, "example", arr.example);
    if (arr.examples.items.len > 0) {
        try w.writeFieldKey(&first, "examples");
        try w.beginArray();
        let exf = true;
        for (ex of arr.examples.items) {
            try w.writeArraySep(&exf);
            try w.writeJsonValue(ex);
        }
        try w.endArray(!exf);
    }
    try w.writeOptJsonValueField(&first, "default", arr.default_val);
    try w.writeOptUsizeField(&first, "maxItems", arr.max_items);
    try w.writeOptUsizeField(&first, "minItems", arr.min_items);
    if (arr.unique_items) {
        try w.writeFieldKey(&first, "uniqueItems");
        try w.writeBool(true);
    }
    if (x := arr.xml) {
        try w.writeFieldKey(&first, "xml");
        try x.writeJson(w);
    }
    try w.writeNonEmptyStringField(&first, "contentEncoding", arr.content_encoding);
    try w.writeNonEmptyStringField(&first, "contentMediaType", arr.content_media_type);
    if (cs := arr.content_schema) {
        try w.writeFieldKey(&first, "contentSchema");
        try writeRefOrSchemaJson(w, cs.*);
    }
    if (ext := arr.extensions) {
        try ext.writeFlattenedJson(w, &first);
    }
    try w.endObject(!first);
}

/// Write a `OneOf` schema into a `JsonWriter`.
pub fn writeOneOfJson(w: *JsonWriter, o: OneOf): !void {
    try w.beginObject();
    let first = true;
    try w.writeFieldKey(&first, "oneOf");
    try w.beginArray();
    let itf = true;
    for (item of o.items.items) {
        try w.writeArraySep(&itf);
        try writeRefOrSchemaJson(w, item);
    }
    try w.endArray(!itf);
    if (!o.schema_type.isAnyValue()) {
        try w.writeFieldKey(&first, "type");
        try o.schema_type.writeJson(w);
    }
    try w.writeOptStringField(&first, "title", o.title);
    try w.writeOptStringField(&first, "description", o.description);
    try w.writeOptJsonValueField(&first, "default", o.default_val);
    try w.writeOptJsonValueField(&first, "example", o.example);
    if (o.examples.items.len > 0) {
        try w.writeFieldKey(&first, "examples");
        try w.beginArray();
        let exf = true;
        for (ex of o.examples.items) {
            try w.writeArraySep(&exf);
            try w.writeJsonValue(ex);
        }
        try w.endArray(!exf);
    }
    if (d := o.discriminator) {
        try w.writeFieldKey(&first, "discriminator");
        try d.writeJson(w);
    }
    if (ext := o.extensions) {
        try ext.writeFlattenedJson(w, &first);
    }
    try w.writeOptBoolField(&first, "readOnly", o.read_only);
    try w.writeOptBoolField(&first, "writeOnly", o.write_only);
    try w.endObject(!first);
}

/// Write an `AllOf` schema into a `JsonWriter`.
pub fn writeAllOfJson(w: *JsonWriter, o: AllOf): !void {
    try w.beginObject();
    let first = true;
    try w.writeFieldKey(&first, "allOf");
    try w.beginArray();
    let itf = true;
    for (item of o.items.items) {
        try w.writeArraySep(&itf);
        try writeRefOrSchemaJson(w, item);
    }
    try w.endArray(!itf);
    if (!o.schema_type.isAnyValue()) {
        try w.writeFieldKey(&first, "type");
        try o.schema_type.writeJson(w);
    }
    try w.writeOptStringField(&first, "title", o.title);
    try w.writeOptStringField(&first, "description", o.description);
    try w.writeOptJsonValueField(&first, "default", o.default_val);
    try w.writeOptJsonValueField(&first, "example", o.example);
    if (o.examples.items.len > 0) {
        try w.writeFieldKey(&first, "examples");
        try w.beginArray();
        let exf = true;
        for (ex of o.examples.items) {
            try w.writeArraySep(&exf);
            try w.writeJsonValue(ex);
        }
        try w.endArray(!exf);
    }
    if (d := o.discriminator) {
        try w.writeFieldKey(&first, "discriminator");
        try d.writeJson(w);
    }
    if (ext := o.extensions) {
        try ext.writeFlattenedJson(w, &first);
    }
    try w.endObject(!first);
}

/// Write an `AnyOf` schema into a `JsonWriter`.
pub fn writeAnyOfJson(w: *JsonWriter, o: AnyOf): !void {
    try w.beginObject();
    let first = true;
    try w.writeFieldKey(&first, "anyOf");
    try w.beginArray();
    let itf = true;
    for (item of o.items.items) {
        try w.writeArraySep(&itf);
        try writeRefOrSchemaJson(w, item);
    }
    try w.endArray(!itf);
    if (!o.schema_type.isAnyValue()) {
        try w.writeFieldKey(&first, "type");
        try o.schema_type.writeJson(w);
    }
    try w.writeOptStringField(&first, "description", o.description);
    try w.writeOptJsonValueField(&first, "default", o.default_val);
    try w.writeOptJsonValueField(&first, "example", o.example);
    if (o.examples.items.len > 0) {
        try w.writeFieldKey(&first, "examples");
        try w.beginArray();
        let exf = true;
        for (ex of o.examples.items) {
            try w.writeArraySep(&exf);
            try w.writeJsonValue(ex);
        }
        try w.endArray(!exf);
    }
    if (d := o.discriminator) {
        try w.writeFieldKey(&first, "discriminator");
        try d.writeJson(w);
    }
    if (ext := o.extensions) {
        try ext.writeFlattenedJson(w, &first);
    }
    try w.endObject(!first);
}

/// Write any `Schema` variant into a `JsonWriter`.
pub fn writeSchemaJson(w: *JsonWriter, s: Schema): !void {
    switch (s.kind) {
        .Array => try writeArrayJson(w, s.array),
        .Object => try writeObjectJson(w, s.object),
        .OneOf => try writeOneOfJson(w, s.one_of),
        .AllOf => try writeAllOfJson(w, s.all_of),
        .AnyOf => try writeAnyOfJson(w, s.any_of),
    }
}

/// Write a `RefOrSchema` into a `JsonWriter`.
pub fn writeRefOrSchemaJson(w: *JsonWriter, r: RefOrSchema): !void {
    switch (r.kind) {
        .Ref => try r.ref_val.writeJson(w),
        .T => try writeSchemaJson(w, r.schema_val),
    }
}

/// Serialize a `Schema` to compact JSON.
pub fn schemaToJson(alloc: std.mem.Allocator, s: Schema): ![]u8 {
    let w = JsonWriter.init(alloc);
    errdefer w.deinit();
    try writeSchemaJson(&w, s);
    return w.toOwnedSlice();
}

/// Serialize a `Schema` to pretty-printed JSON.
pub fn schemaToPrettyJson(alloc: std.mem.Allocator, s: Schema): ![]u8 {
    let w = JsonWriter.initPretty(alloc);
    errdefer w.deinit();
    try writeSchemaJson(&w, s);
    return w.toOwnedSlice();
}

/// Serialize a `RefOrSchema` to compact JSON.
pub fn refOrSchemaToJson(alloc: std.mem.Allocator, r: RefOrSchema): ![]u8 {
    let w = JsonWriter.init(alloc);
    errdefer w.deinit();
    try writeRefOrSchemaJson(&w, r);
    return w.toOwnedSlice();
}

/// Serialize a `RefOrSchema` to pretty-printed JSON.
pub fn refOrSchemaToPrettyJson(alloc: std.mem.Allocator, r: RefOrSchema): ![]u8 {
    let w = JsonWriter.initPretty(alloc);
    errdefer w.deinit();
    try writeRefOrSchemaJson(&w, r);
    return w.toOwnedSlice();
}
