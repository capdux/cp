// Implements ObjectBuilder, ArrayBuilder, and ToArray conversion helpers
// mirroring `crates.io/utoipa@6.0.0/src/openapi/schema.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { Extensions, Deprecated, Number } from "./extensions.cp";
import { Xml } from "./xml.cp";
import {
    Type,
    SchemaType,
    SchemaFormat,
    Ref,
    AdditionalProperties,
    ArrayItems,
    PropertyEntry,
    Object,
    Array,
    Schema,
    RefOrSchema,
} from "./schema_types.cp";

// ============================================================================
// ObjectBuilder
// ============================================================================

/// Fluent builder for constructing OpenAPI `Object` schemas.
pub struct ObjectBuilder {
    pub inner: Object = .{},

    /// Construct a new `ObjectBuilder` (defaults to `Type.Object`).
    pub static fn new(): ObjectBuilder {
        return ObjectBuilder { inner: Object.new() };
    }

    /// Construct an `ObjectBuilder` initialized from an existing `Object`.
    pub static fn fromObject(obj: Object): ObjectBuilder {
        return ObjectBuilder { inner: obj };
    }

    /// Set `schema_type` from a `SchemaType`.
    pub fn schemaType(st: SchemaType): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.schema_type = st;
        return next;
    }

    /// Set `schema_type` from a single primitive `Type`.
    pub fn withType(t: Type): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.schema_type = SchemaType.new(t);
        return next;
    }

    /// Set additional format for detailing the schema type.
    pub fn format(fmt_val: SchemaFormat?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.format = fmt_val;
        return next;
    }

    /// Add or replace a property on this `Object`.
    pub fn property(alloc: std.mem.Allocator, property_name: []const u8, component: RefOrSchema): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.properties.items.len) {
            if (std.mem.eql(u8, next.inner.properties.items[i].name, property_name)) {
                next.inner.properties.items[i].schema = component;
                return next;
            }
            i += 1;
        }
        try next.inner.properties.append(alloc, PropertyEntry {
            name: property_name,
            schema: component,
        });
        return next;
    }

    /// Add or replace a property using an `Object` value directly.
    pub fn propertyObject(alloc: std.mem.Allocator, property_name: []const u8, obj: Object): !ObjectBuilder {
        return _.property(alloc, property_name, RefOrSchema.fromObject(obj));
    }

    /// Add or replace a property referencing another schema via `Ref`.
    pub fn propertyRef(alloc: std.mem.Allocator, property_name: []const u8, ref_val: Ref): !ObjectBuilder {
        return _.property(alloc, property_name, RefOrSchema.fromRef(ref_val));
    }

    /// Set `additionalProperties` constraint (useful for typed maps).
    pub fn additionalProperties(alloc: std.mem.Allocator, ap: AdditionalProperties?): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        if (val := ap) {
            let ptr = try unsafe { alloc.create(AdditionalProperties) };
            ptr.* = val;
            next.inner.additional_properties = ptr;
        } else {
            next.inner.additional_properties = null;
        }
        return next;
    }

    /// Set `propertyNames` schema constraint.
    pub fn propertyNames(alloc: std.mem.Allocator, prop_names: Schema?): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        if (val := prop_names) {
            let ptr = try unsafe { alloc.create(Schema) };
            ptr.* = val;
            next.inner.property_names = ptr;
        } else {
            next.inner.property_names = null;
        }
        return next;
    }

    /// Add a required field name.
    pub fn required(alloc: std.mem.Allocator, required_field: []const u8): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        try next.inner.required.append(alloc, required_field);
        return next;
    }

    /// Set the title of the `Object`.
    pub fn title(val: ([]const u8)?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.title = val;
        return next;
    }

    /// Set markdown description of the `Object`.
    pub fn description(val: ([]const u8)?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    /// Set default value.
    pub fn defaultVal(val: JsonValue?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.default_val = val;
        return next;
    }

    /// Set deprecated status.
    pub fn deprecated(val: Deprecated?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.deprecated = val;
        return next;
    }

    /// Set enum variants (`"enum": [...]`).
    pub fn enumValues(alloc: std.mem.Allocator, values: ([]const JsonValue)?): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.enum_values.clearRetainingCapacity();
        if (vals := values) {
            next.inner.has_enum_values = true;
            for (v of vals) {
                try next.inner.enum_values.append(alloc, v);
            }
        } else {
            next.inner.has_enum_values = false;
        }
        return next;
    }

    /// Set legacy single example value.
    pub fn example(val: JsonValue?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    /// Set OpenAPI 3.1 `examples` array.
    pub fn examples(alloc: std.mem.Allocator, values: []const JsonValue): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.examples.clearRetainingCapacity();
        for (v of values) {
            try next.inner.examples.append(alloc, v);
        }
        return next;
    }

    /// Set `writeOnly` flag.
    pub fn writeOnly(val: bool): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.write_only = val;
        return next;
    }

    /// Set `readOnly` flag.
    pub fn readOnly(val: bool): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.read_only = val;
        return next;
    }

    /// Set `Xml` formatting metadata.
    pub fn xml(val: Xml?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.xml = val;
        return next;
    }

    /// Set `multipleOf` numeric validation constraint.
    pub fn multipleOf(val: Number?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.multiple_of = val;
        return next;
    }

    /// Set inclusive `maximum` numeric validation constraint.
    pub fn maximum(val: Number?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.maximum = val;
        return next;
    }

    /// Set inclusive `minimum` numeric validation constraint.
    pub fn minimum(val: Number?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.minimum = val;
        return next;
    }

    /// Set `exclusiveMaximum` numeric validation constraint.
    pub fn exclusiveMaximum(val: Number?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.exclusive_maximum = val;
        return next;
    }

    /// Set `exclusiveMinimum` numeric validation constraint.
    pub fn exclusiveMinimum(val: Number?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.exclusive_minimum = val;
        return next;
    }

    /// Set `maxLength` string validation constraint.
    pub fn maxLength(val: usize?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.max_length = val;
        return next;
    }

    /// Set `minLength` string validation constraint.
    pub fn minLength(val: usize?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.min_length = val;
        return next;
    }

    /// Set ECMA-262 `pattern` regex constraint for string values.
    pub fn pattern(val: ([]const u8)?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.pattern = val;
        return next;
    }

    /// Set `maxProperties` constraint.
    pub fn maxProperties(val: usize?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.max_properties = val;
        return next;
    }

    /// Set `minProperties` constraint.
    pub fn minProperties(val: usize?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.min_properties = val;
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Set `contentEncoding` (e.g. `"base64"`).
    pub fn contentEncoding(val: []const u8): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.content_encoding = val;
        return next;
    }

    /// Set `contentMediaType` (e.g. `"application/json"`).
    pub fn contentMediaType(val: []const u8): ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        next.inner.content_media_type = val;
        return next;
    }

    /// Set `contentSchema` for string-encoded content.
    pub fn contentSchema(alloc: std.mem.Allocator, cs: RefOrSchema?): !ObjectBuilder {
        let next = ObjectBuilder { inner: _.inner };
        if (val := cs) {
            let ptr = try unsafe { alloc.create(RefOrSchema) };
            ptr.* = val;
            next.inner.content_schema = ptr;
        } else {
            next.inner.content_schema = null;
        }
        return next;
    }

    /// Wrap this object schema into an `ArrayBuilder` (`to_array_builder!`).
    pub fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder {
        const arr = try Array.new(alloc, _.toRefOr());
        return ArrayBuilder { inner: arr };
    }

    /// Finalize and return the `Object`.
    pub fn build(): Object {
        return _.inner;
    }

    /// Finalize as `Schema.Object`.
    pub fn toSchema(): Schema {
        return Schema.fromObject(_.inner);
    }

    /// Finalize as `RefOrSchema.T(Schema.Object)`.
    pub fn toRefOr(): RefOrSchema {
        return RefOrSchema.fromObject(_.inner);
    }
}

// ============================================================================
// ArrayBuilder
// ============================================================================

/// Fluent builder for constructing OpenAPI `Array` schemas.
pub struct ArrayBuilder {
    pub inner: Array = .{},

    /// Construct a new `ArrayBuilder`.
    pub static fn new(): ArrayBuilder {
        return ArrayBuilder { inner: Array {} };
    }

    /// Construct an `ArrayBuilder` initialized from an existing `Array`.
    pub static fn fromArray(arr: Array): ArrayBuilder {
        return ArrayBuilder { inner: arr };
    }

    /// Set `items` schema for array elements.
    pub fn items(val: ArrayItems): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.items = val;
        return next;
    }

    /// Set `items` from a `RefOrSchema`.
    pub fn itemsSchema(alloc: std.mem.Allocator, item_schema: RefOrSchema): !ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.items = try ArrayItems.fromRefOr(alloc, item_schema);
        return next;
    }

    /// Set `prefixItems` for tuple validation.
    pub fn prefixItems(alloc: std.mem.Allocator, items_slice: []const Schema): !ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.prefix_items.clearRetainingCapacity();
        for (item of items_slice) {
            try next.inner.prefix_items.append(alloc, item);
        }
        return next;
    }

    /// Set `schema_type` (e.g. `SchemaType.nullable(alloc, Type.Array)`).
    pub fn schemaType(st: SchemaType): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.schema_type = st;
        return next;
    }

    /// Set title of the `Array`.
    pub fn title(val: ([]const u8)?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.title = val;
        return next;
    }

    /// Set description of the `Array`.
    pub fn description(val: ([]const u8)?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    /// Set deprecated status.
    pub fn deprecated(val: Deprecated?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.deprecated = val;
        return next;
    }

    /// Set legacy single example value.
    pub fn example(val: JsonValue?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    /// Set OpenAPI 3.1 `examples` array.
    pub fn examples(alloc: std.mem.Allocator, values: []const JsonValue): !ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.examples.clearRetainingCapacity();
        for (v of values) {
            try next.inner.examples.append(alloc, v);
        }
        return next;
    }

    /// Set default value.
    pub fn defaultVal(val: JsonValue?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.default_val = val;
        return next;
    }

    /// Set `maxItems`.
    pub fn maxItems(val: usize?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.max_items = val;
        return next;
    }

    /// Set `minItems`.
    pub fn minItems(val: usize?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.min_items = val;
        return next;
    }

    /// Set `uniqueItems`.
    pub fn uniqueItems(val: bool): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.unique_items = val;
        return next;
    }

    /// Set `Xml` formatting.
    pub fn xml(val: Xml?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.xml = val;
        return next;
    }

    /// Set `contentEncoding`.
    pub fn contentEncoding(val: []const u8): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.content_encoding = val;
        return next;
    }

    /// Set `contentMediaType`.
    pub fn contentMediaType(val: []const u8): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.content_media_type = val;
        return next;
    }

    /// Set `contentSchema`.
    pub fn contentSchema(alloc: std.mem.Allocator, cs: RefOrSchema?): !ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        if (val := cs) {
            let ptr = try unsafe { alloc.create(RefOrSchema) };
            ptr.* = val;
            next.inner.content_schema = ptr;
        } else {
            next.inner.content_schema = null;
        }
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ArrayBuilder {
        let next = ArrayBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Wrap this array schema into an outer `ArrayBuilder` (nested arrays).
    pub fn toArrayBuilder(alloc: std.mem.Allocator): !ArrayBuilder {
        const arr = try Array.new(alloc, _.toRefOr());
        return ArrayBuilder { inner: arr };
    }

    /// Finalize and return the `Array`.
    pub fn build(): Array {
        return _.inner;
    }

    /// Finalize as `Schema.Array`.
    pub fn toSchema(): Schema {
        return Schema.fromArray(_.inner);
    }

    /// Finalize as `RefOrSchema.T(Schema.Array)`.
    pub fn toRefOr(): RefOrSchema {
        return RefOrSchema.fromArray(_.inner);
    }
}

// ============================================================================
// ToArray Conversion Helpers
// ============================================================================

/// Wrap a `RefOrSchema` in an `Array` schema (mirrors `ToArray::to_array`).
pub fn refOrSchemaToArray(alloc: std.mem.Allocator, s: RefOrSchema): !Array {
    return Array.new(alloc, s);
}

/// Wrap an `Object` in an `Array` schema.
pub fn objectToArray(alloc: std.mem.Allocator, o: Object): !Array {
    return Array.new(alloc, RefOrSchema.fromObject(o));
}

/// Wrap a `Ref` in an `Array` schema.
pub fn refToArray(alloc: std.mem.Allocator, r: Ref): !Array {
    return Array.new(alloc, RefOrSchema.fromRef(r));
}

/// Wrap an `Array` in an outer `Array` schema.
pub fn arrayToArray(alloc: std.mem.Allocator, a: Array): !Array {
    return Array.new(alloc, RefOrSchema.fromArray(a));
}
