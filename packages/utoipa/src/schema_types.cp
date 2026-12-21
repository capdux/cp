// Implements core OpenAPI Schema types, formats, Discriminator, Ref/RefBuilder,
// and data structures for Object, Array, OneOf, AllOf, AnyOf, Schema, and RefOrSchema
// mirroring `crates.io/utoipa@6.0.0/src/openapi/schema.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { JsonValue } from "cap:json";
import { Extensions, Deprecated, Number, JsonWriter, optStrEql, optExtensionsEql, jsonValueEql } from "./extensions.cp";
import { Xml } from "./xml.cp";

// ============================================================================
// Type & SchemaType
// ============================================================================

/// Represents a JSON Schema / OpenAPI 3.1 primitive data type.
pub enum Type {
    Object,
    String,
    Integer,
    Number,
    Boolean,
    Array,
    Null,

    pub static fn defaultValue(): Type {
        return Type.Object;
    }

    /// Return the lowercase JSON Schema type name.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Object => "object",
            .String => "string",
            .Integer => "integer",
            .Number => "number",
            .Boolean => "boolean",
            .Array => "array",
            .Null => "null",
        };
    }

    /// Parse a lowercase JSON Schema type string.
    pub static fn fromStr(s: []const u8): Type? {
        if (std.mem.eql(u8, s, "object")) return Type.Object;
        if (std.mem.eql(u8, s, "string")) return Type.String;
        if (std.mem.eql(u8, s, "integer")) return Type.Integer;
        if (std.mem.eql(u8, s, "number")) return Type.Number;
        if (std.mem.eql(u8, s, "boolean")) return Type.Boolean;
        if (std.mem.eql(u8, s, "array")) return Type.Array;
        if (std.mem.eql(u8, s, "null")) return Type.Null;
        return null;
    }
}

/// Discriminant for `SchemaType`.
pub enum SchemaTypeKind {
    /// Single type (OpenAPI 3.0 & 3.1).
    Single,
    /// Array of types (OpenAPI 3.1 nullable/union types, e.g. `["string", "null"]`).
    Array,
    /// Typeless schema (omits `"type"` in JSON).
    AnyValue,
}

/// Represents the `"type"` keyword of a `Schema` (single type, type array, or typeless).
pub struct SchemaType {
    pub kind: SchemaTypeKind = SchemaTypeKind.Single,
    pub single: Type = Type.Object,
    pub array: std.ArrayListUnmanaged(Type) = .empty,

    /// Instantiate a single-type `SchemaType`.
    pub static fn new(t: Type): SchemaType {
        return SchemaType {
            kind: SchemaTypeKind.Single,
            single: t,
        };
    }

    /// Instantiate a typeless `SchemaType.AnyValue`.
    pub static fn any(): SchemaType {
        return SchemaType {
            kind: SchemaTypeKind.AnyValue,
        };
    }

    /// Instantiate a multi-type `SchemaType` from a slice of `Type`.
    pub static fn fromSlice(alloc: std.mem.Allocator, types: []const Type): !SchemaType {
        let arr = ManagedVec<Type>.init(alloc);
        for (t of types) {
            try arr.push(t);
        }
        return SchemaType {
            kind: SchemaTypeKind.Array,
            array: arr,
        };
    }

    /// Instantiate a nullable `SchemaType` (`[t, Type.Null]`).
    pub static fn nullable(alloc: std.mem.Allocator, t: Type): !SchemaType {
        const pair: [2]Type = [ t, Type.Null ];
        return SchemaType.fromSlice(alloc, pair[0..]);
    }

    /// Return `true` if this `SchemaType` is `AnyValue`.
    pub fn isAnyValue(): bool {
        return _.kind == SchemaTypeKind.AnyValue;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == SchemaTypeKind.Array) {
            _.array.deinit(alloc);
        }
    }

    pub fn eql(other: SchemaType): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Single => _.single == other.single,
            .AnyValue => true,
            .Array => {
                if (_.array.items.len != other.array.items.len) return false;
                let i: usize = 0;
                while (i < _.array.items.len) {
                    if (_.array.items[i] != other.array.items[i]) return false;
                    i += 1;
                }
                return true;
            },
        };
    }

    /// Write this `SchemaType` as a JSON string or array of strings.
    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Single => try w.writeString(_.single.asStr()),
            .Array => {
                try w.beginArray();
                let first = true;
                for (t of _.array.items) {
                    try w.writeArraySep(&first);
                    try w.writeString(t.asStr());
                }
                try w.endArray(!first);
            },
            .AnyValue => try w.writeNull(),
        }
    }
}

// ============================================================================
// KnownFormat & SchemaFormat
// ============================================================================

/// Known schema format modifiers defined by OpenAPI 3.1 and JSON Schema Validation.
pub enum KnownFormat {
    Int8,
    Int16,
    Int32,
    Int64,
    UInt8,
    UInt16,
    UInt32,
    UInt64,
    Float,
    Double,
    Byte,
    Binary,
    Time,
    Date,
    DateTime,
    Duration,
    Password,
    Uuid,
    Ulid,
    Uri,
    UriReference,
    Iri,
    IriReference,
    Email,
    IdnEmail,
    Hostname,
    IdnHostname,
    Ipv4,
    Ipv6,
    UriTemplate,
    JsonPointer,
    RelativeJsonPointer,
    Regex,

    /// Return the kebab-case OpenAPI format string.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Int8 => "int8",
            .Int16 => "int16",
            .Int32 => "int32",
            .Int64 => "int64",
            .UInt8 => "uint8",
            .UInt16 => "uint16",
            .UInt32 => "uint32",
            .UInt64 => "uint64",
            .Float => "float",
            .Double => "double",
            .Byte => "byte",
            .Binary => "binary",
            .Time => "time",
            .Date => "date",
            .DateTime => "date-time",
            .Duration => "duration",
            .Password => "password",
            .Uuid => "uuid",
            .Ulid => "ulid",
            .Uri => "uri",
            .UriReference => "uri-reference",
            .Iri => "iri",
            .IriReference => "iri-reference",
            .Email => "email",
            .IdnEmail => "idn-email",
            .Hostname => "hostname",
            .IdnHostname => "idn-hostname",
            .Ipv4 => "ipv4",
            .Ipv6 => "ipv6",
            .UriTemplate => "uri-template",
            .JsonPointer => "json-pointer",
            .RelativeJsonPointer => "relative-json-pointer",
            .Regex => "regex",
        };
    }
}

/// Discriminant for `SchemaFormat`.
pub enum SchemaFormatKind {
    Known,
    Custom,
}

/// Additional format modifier for a `SchemaType`.
pub struct SchemaFormat {
    pub kind: SchemaFormatKind = SchemaFormatKind.Known,
    pub known: KnownFormat = KnownFormat.Int32,
    pub custom: []const u8 = "",

    /// Construct a `SchemaFormat` from a `KnownFormat`.
    pub static fn fromKnown(k: KnownFormat): SchemaFormat {
        return SchemaFormat { kind: SchemaFormatKind.Known, known: k };
    }

    /// Construct a custom `SchemaFormat`.
    pub static fn fromCustom(s: []const u8): SchemaFormat {
        return SchemaFormat { kind: SchemaFormatKind.Custom, custom: s };
    }

    /// Return the serialized format string.
    pub fn asStr(): []const u8 {
        return switch (_.kind) {
            .Known => _.known.asStr(),
            .Custom => _.custom,
        };
    }

    pub fn eql(other: SchemaFormat): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }
}

// ============================================================================
// Discriminator
// ============================================================================

/// Single payload-value to schema-ref mapping entry in a `Discriminator`.
pub struct DiscriminatorMappingEntry {
    pub key: []const u8 = "",
    pub value: []const u8 = "",
}

/// OpenAPI Discriminator object used with `OneOf` / `AnyOf` / `AllOf` polymorphic schemas.
pub struct Discriminator {
    /// Property name in the payload used to discriminate between schemas.
    pub property_name: []const u8 = "",
    /// Optional mapping between payload values and schema names or `$ref` URIs.
    pub mapping: std.ArrayListUnmanaged(DiscriminatorMappingEntry) = .empty,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `Discriminator` with property name.
    pub static fn new(property_name: []const u8): Discriminator {
        return Discriminator { property_name: property_name };
    }

    /// Construct a new `Discriminator` with property name and initial mappings.
    pub static fn withMapping(
        alloc: std.mem.Allocator,
        property_name: []const u8,
        entries: []const DiscriminatorMappingEntry,
    ): !Discriminator {
        let d = Discriminator.new(property_name);
        for (e of entries) {
            try d.addMapping(alloc, e.key, e.value);
        }
        return d;
    }

    /// Add or replace a mapping entry.
    pub fn addMapping(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.mapping.items.len) {
            if (std.mem.eql(u8, _.mapping.items[i].key, key)) {
                _.mapping.items[i].value = value;
                return;
            }
            i += 1;
        }
        try _.mapping.append(alloc, DiscriminatorMappingEntry { key: key, value: value });
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.mapping.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "propertyName");
        try w.writeString(_.property_name);
        if (_.mapping.items.len > 0) {
            try w.writeFieldKey(&first, "mapping");
            try w.beginObject();
            let mf = true;
            for (e of _.mapping.items) {
                try w.writeFieldKey(&mf, e.key);
                try w.writeString(e.value);
            }
            try w.endObject(!mf);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

// ============================================================================
// Ref & RefBuilder
// ============================================================================

/// OpenAPI Reference Object (`$ref`) with OpenAPI 3.1 sibling keywords.
pub struct Ref {
    /// Reference URI (`$ref`), e.g. `"#/components/schemas/Pet"`.
    pub ref_location: []const u8 = "",
    /// Whether `ref_location` is heap-owned and should be freed in `deinit`.
    pub owned_ref: bool = false,
    /// Optional description overriding the referenced component's description.
    pub description: []const u8 = "",
    /// Optional summary overriding the referenced component's summary.
    pub summary: []const u8 = "",
    /// Optional OpenAPI 3.1 sibling `readOnly`.
    pub read_only: bool? = null,
    /// Optional OpenAPI 3.1 sibling `writeOnly`.
    pub write_only: bool? = null,
    /// Optional OpenAPI 3.1 sibling `default`.
    pub default_val: JsonValue? = null,
    /// Optional OpenAPI 3.1 sibling `title`.
    pub title: ([]const u8)? = null,

    /// Construct a new `Ref` with a custom `$ref` URI.
    pub static fn new(ref_location: []const u8): Ref {
        return Ref { ref_location: ref_location };
    }

    /// Construct a `Ref` pointing to `#/components/schemas/<schema_name>`.
    pub static fn fromSchemaName(alloc: std.mem.Allocator, schema_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/schemas/", schema_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    /// Construct a `Ref` pointing to `#/components/responses/<response_name>`.
    pub static fn fromResponseName(alloc: std.mem.Allocator, response_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/responses/", response_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    /// Construct a `Ref` pointing to `#/components/parameters/<param_name>`.
    pub static fn fromParameterName(alloc: std.mem.Allocator, param_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/parameters/", param_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    /// Construct a `Ref` pointing to `#/components/headers/<header_name>`.
    pub static fn fromHeaderName(alloc: std.mem.Allocator, header_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/headers/", header_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    /// Construct a `Ref` pointing to `#/components/requestBodies/<body_name>`.
    pub static fn fromRequestBodyName(alloc: std.mem.Allocator, body_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/requestBodies/", body_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    /// Construct a `Ref` pointing to `#/components/mediaTypes/<media_name>`.
    pub static fn fromMediaTypeName(alloc: std.mem.Allocator, media_name: []const u8): !Ref {
        const parts: [2][]const u8 = [ "#/components/mediaTypes/", media_name ];
        const loc = try std.mem.concat(alloc, u8, parts[0..]);
        return Ref { ref_location: loc, owned_ref: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_ref) {
            unsafe { alloc.free(_.ref_location); }
            _.owned_ref = false;
        }
    }

    pub fn eql(other: Ref): bool {
        if (!std.mem.eql(u8, _.ref_location, other.ref_location)) return false;
        if (!std.mem.eql(u8, _.description, other.description)) return false;
        if (!std.mem.eql(u8, _.summary, other.summary)) return false;
        if (_.read_only != other.read_only) return false;
        if (_.write_only != other.write_only) return false;
        if (!optStrEql(_.title, other.title)) return false;
        if (_.default_val == null and other.default_val != null) return false;
        if (_.default_val != null and other.default_val == null) return false;
        if (_.default_val != null and !jsonValueEql(_.default_val.?, other.default_val.?)) return false;
        return true;
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "$ref");
        try w.writeString(_.ref_location);
        try w.writeNonEmptyStringField(&first, "description", _.description);
        try w.writeNonEmptyStringField(&first, "summary", _.summary);
        try w.writeOptBoolField(&first, "readOnly", _.read_only);
        try w.writeOptBoolField(&first, "writeOnly", _.write_only);
        try w.writeOptJsonValueField(&first, "default", _.default_val);
        try w.writeOptStringField(&first, "title", _.title);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `Ref`.
pub struct RefBuilder {
    pub inner: Ref = .{},

    pub static fn new(): RefBuilder {
        return RefBuilder {};
    }

    pub fn refLocation(loc: []const u8): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.ref_location = loc;
        next.inner.owned_ref = false;
        return next;
    }

    pub fn refLocationFromSchemaName(alloc: std.mem.Allocator, schema_name: []const u8): !RefBuilder {
        let next = RefBuilder { inner: _.inner };
        const parts: [2][]const u8 = [ "#/components/schemas/", schema_name ];
        next.inner.ref_location = try std.mem.concat(alloc, u8, parts[0..]);
        next.inner.owned_ref = true;
        return next;
    }

    pub fn description(desc: ([]const u8)?): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.description = desc ?? "";
        return next;
    }

    pub fn summary(s: []const u8): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.summary = s;
        return next;
    }

    pub fn readOnly(v: bool): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.read_only = v;
        return next;
    }

    pub fn writeOnly(v: bool): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.write_only = v;
        return next;
    }

    pub fn defaultVal(v: JsonValue?): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.default_val = v;
        return next;
    }

    pub fn title(t: ([]const u8)?): RefBuilder {
        let next = RefBuilder { inner: _.inner };
        next.inner.title = t;
        return next;
    }

    pub fn build(): Ref {
        return _.inner;
    }
}

// ============================================================================
// Mutually Recursive Core Schema Data Structures
// ============================================================================

/// Discriminant for `AdditionalProperties`.
pub enum AdditionalPropertiesKind {
    RefOr,
    FreeForm,
}

/// Defines values of map fields on an `Object` schema (`additionalProperties`).
pub struct AdditionalProperties {
    pub kind: AdditionalPropertiesKind = AdditionalPropertiesKind.FreeForm,
    pub ref_or: (*RefOrSchema)? = null,
    pub free_form: bool = true,

    /// Allow or disallow free-form additional properties (`true` or `false`).
    pub static fn fromFreeForm(allow: bool): AdditionalProperties {
        return AdditionalProperties {
            kind: AdditionalPropertiesKind.FreeForm,
            free_form: allow,
        };
    }

    /// Constrain additional properties to a specific `RefOrSchema`.
    pub static fn fromRefOr(alloc: std.mem.Allocator, schema: RefOrSchema): !AdditionalProperties {
        let ptr = try unsafe { alloc.create(RefOrSchema) };
        ptr.* = schema;
        return AdditionalProperties {
            kind: AdditionalPropertiesKind.RefOr,
            ref_or: ptr,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ptr := _.ref_or) {
            ptr.deinit(alloc);
            unsafe { alloc.destroy(ptr); }
            _.ref_or = null;
        }
    }
}

/// Discriminant for `ArrayItems`.
pub enum ArrayItemsKind {
    RefOrSchema,
    False,
}

/// Represents `items` in a JSON Schema `Array`.
pub struct ArrayItems {
    pub kind: ArrayItemsKind = ArrayItemsKind.RefOrSchema,
    pub schema: (*RefOrSchema)? = null,

    /// Construct `ArrayItems.False` (`"items": false`).
    pub static fn disallowExtra(): ArrayItems {
        return ArrayItems { kind: ArrayItemsKind.False, schema: null };
    }

    /// Construct `ArrayItems` wrapping a `RefOrSchema`.
    pub static fn fromRefOr(alloc: std.mem.Allocator, item_schema: RefOrSchema): !ArrayItems {
        let ptr = try unsafe { alloc.create(RefOrSchema) };
        ptr.* = item_schema;
        return ArrayItems {
            kind: ArrayItemsKind.RefOrSchema,
            schema: ptr,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ptr := _.schema) {
            ptr.deinit(alloc);
            unsafe { alloc.destroy(ptr); }
            _.schema = null;
        }
    }
}

/// Single property entry in `Object.properties`.
pub struct PropertyEntry {
    pub name: []const u8 = "",
    pub schema: RefOrSchema = .{},
}

/// OpenAPI Schema Object describing an object, primitive field, or enum.
pub struct Object {
    pub schema_type: SchemaType = .{},
    pub title: ([]const u8)? = null,
    pub format: SchemaFormat? = null,
    pub description: ([]const u8)? = null,
    pub default_val: JsonValue? = null,
    pub enum_values: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub has_enum_values: bool = false,
    pub required: std.ArrayListUnmanaged([]const u8) = .empty,
    pub properties: std.ArrayListUnmanaged(PropertyEntry) = .empty,
    pub additional_properties: (*AdditionalProperties)? = null,
    pub property_names: (*Schema)? = null,
    pub deprecated: Deprecated? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub write_only: bool? = null,
    pub read_only: bool? = null,
    pub xml: Xml? = null,
    pub multiple_of: Number? = null,
    pub maximum: Number? = null,
    pub minimum: Number? = null,
    pub exclusive_maximum: Number? = null,
    pub exclusive_minimum: Number? = null,
    pub max_length: usize? = null,
    pub min_length: usize? = null,
    pub pattern: ([]const u8)? = null,
    pub max_properties: usize? = null,
    pub min_properties: usize? = null,
    pub extensions: Extensions? = null,
    pub content_encoding: []const u8 = "",
    pub content_media_type: []const u8 = "",
    pub content_schema: (*RefOrSchema)? = null,

    /// Construct a new `Object` with default `Type.Object`.
    pub static fn new(): Object {
        return Object {};
    }

    /// Construct a new `Object` with the given `SchemaType`.
    pub static fn withSchemaType(st: SchemaType): Object {
        return Object { schema_type: st };
    }

    /// Construct a new `Object` with the given primitive `Type`.
    pub static fn withType(t: Type): Object {
        return Object { schema_type: SchemaType.new(t) };
    }

    /// Look up a property schema by name.
    pub fn getProperty(prop_name: []const u8): RefOrSchema? {
        for (p of _.properties.items) {
            if (std.mem.eql(u8, p.name, prop_name)) return p.schema;
        }
        return null;
    }

    /// Release all heap memory owned by this `Object`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.schema_type.deinit(alloc);
        _.enum_values.deinit(alloc);
        _.required.deinit(alloc);
        let i: usize = 0;
        while (i < _.properties.items.len) {
            _.properties.items[i].schema.deinit(alloc);
            i += 1;
        }
        _.properties.deinit(alloc);
        if (ap := _.additional_properties) {
            ap.deinit(alloc);
            unsafe { alloc.destroy(ap); }
            _.additional_properties = null;
        }
        if (pn := _.property_names) {
            pn.deinit(alloc);
            unsafe { alloc.destroy(pn); }
            _.property_names = null;
        }
        _.examples.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
        if (cs := _.content_schema) {
            cs.deinit(alloc);
            unsafe { alloc.destroy(cs); }
            _.content_schema = null;
        }
    }
}

/// OpenAPI Schema Array describing a `Vec` / slice / tuple of items.
pub struct Array {
    pub schema_type: SchemaType = SchemaType.new(Type.Array),
    pub title: ([]const u8)? = null,
    pub items: ArrayItems = .{},
    pub prefix_items: std.ArrayListUnmanaged(Schema) = .empty,
    pub description: ([]const u8)? = null,
    pub deprecated: Deprecated? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub default_val: JsonValue? = null,
    pub max_items: usize? = null,
    pub min_items: usize? = null,
    pub unique_items: bool = false,
    pub xml: Xml? = null,
    pub content_encoding: []const u8 = "",
    pub content_media_type: []const u8 = "",
    pub content_schema: (*RefOrSchema)? = null,
    pub extensions: Extensions? = null,

    /// Construct a new `Array` with the given item schema.
    pub static fn new(alloc: std.mem.Allocator, item_schema: RefOrSchema): !Array {
        return Array {
            schema_type: SchemaType.new(Type.Array),
            items: try ArrayItems.fromRefOr(alloc, item_schema),
        };
    }

    /// Construct a new nullable `Array` (`type: ["array", "null"]`).
    pub static fn newNullable(alloc: std.mem.Allocator, item_schema: RefOrSchema): !Array {
        return Array {
            schema_type: try SchemaType.nullable(alloc, Type.Array),
            items: try ArrayItems.fromRefOr(alloc, item_schema),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.schema_type.deinit(alloc);
        _.items.deinit(alloc);
        let i: usize = 0;
        while (i < _.prefix_items.items.len) {
            _.prefix_items.items[i].deinit(alloc);
            i += 1;
        }
        _.prefix_items.deinit(alloc);
        _.examples.deinit(alloc);
        if (cs := _.content_schema) {
            cs.deinit(alloc);
            unsafe { alloc.destroy(cs); }
            _.content_schema = null;
        }
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }
}

/// Composite `oneOf` OpenAPI Schema Object.
pub struct OneOf {
    pub items: std.ArrayListUnmanaged(RefOrSchema) = .empty,
    pub schema_type: SchemaType = SchemaType.any(),
    pub title: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub default_val: JsonValue? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub discriminator: Discriminator? = null,
    pub extensions: Extensions? = null,
    pub read_only: bool? = null,
    pub write_only: bool? = null,

    pub static fn new(): OneOf {
        return OneOf { schema_type: SchemaType.any() };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !OneOf {
        let o = OneOf.new();
        try o.items.ensureTotalCapacity(alloc, capacity);
        return o;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        _.schema_type.deinit(alloc);
        _.examples.deinit(alloc);
        if (_.discriminator != null) _.discriminator.?.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }
}

/// Composite `allOf` OpenAPI Schema Object.
pub struct AllOf {
    pub items: std.ArrayListUnmanaged(RefOrSchema) = .empty,
    pub schema_type: SchemaType = SchemaType.any(),
    pub title: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub default_val: JsonValue? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub discriminator: Discriminator? = null,
    pub extensions: Extensions? = null,

    pub static fn new(): AllOf {
        return AllOf { schema_type: SchemaType.any() };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !AllOf {
        let o = AllOf.new();
        try o.items.ensureTotalCapacity(alloc, capacity);
        return o;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        _.schema_type.deinit(alloc);
        _.examples.deinit(alloc);
        if (_.discriminator != null) _.discriminator.?.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }
}

/// Composite `anyOf` OpenAPI Schema Object.
pub struct AnyOf {
    pub items: std.ArrayListUnmanaged(RefOrSchema) = .empty,
    pub schema_type: SchemaType = SchemaType.any(),
    pub description: ([]const u8)? = null,
    pub default_val: JsonValue? = null,
    pub example: JsonValue? = null,
    pub examples: std.ArrayListUnmanaged(JsonValue) = .empty,
    pub discriminator: Discriminator? = null,
    pub extensions: Extensions? = null,

    pub static fn new(): AnyOf {
        return AnyOf { schema_type: SchemaType.any() };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, capacity: usize): !AnyOf {
        let o = AnyOf.new();
        try o.items.ensureTotalCapacity(alloc, capacity);
        return o;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
        _.schema_type.deinit(alloc);
        _.examples.deinit(alloc);
        if (_.discriminator != null) _.discriminator.?.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }
}

/// Discriminant for `Schema` variants.
pub enum SchemaKind {
    Array,
    Object,
    OneOf,
    AllOf,
    AnyOf,
}

/// Super type for OpenAPI Schema Object (`Array`, `Object`, `OneOf`, `AllOf`, `AnyOf`).
pub struct Schema {
    pub kind: SchemaKind = SchemaKind.Object,
    pub array: Array = .{},
    pub object: Object = .{},
    pub one_of: OneOf = .{},
    pub all_of: AllOf = .{},
    pub any_of: AnyOf = .{},

    pub static fn defaultValue(): Schema {
        return Schema { kind: SchemaKind.Object, object: Object.new() };
    }

    pub static fn fromObject(v: Object): Schema {
        return Schema { kind: SchemaKind.Object, object: v };
    }

    pub static fn fromArray(v: Array): Schema {
        return Schema { kind: SchemaKind.Array, array: v };
    }

    pub static fn fromOneOf(v: OneOf): Schema {
        return Schema { kind: SchemaKind.OneOf, one_of: v };
    }

    pub static fn fromAllOf(v: AllOf): Schema {
        return Schema { kind: SchemaKind.AllOf, all_of: v };
    }

    pub static fn fromAnyOf(v: AnyOf): Schema {
        return Schema { kind: SchemaKind.AnyOf, any_of: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Array => _.array.deinit(alloc),
            .Object => _.object.deinit(alloc),
            .OneOf => _.one_of.deinit(alloc),
            .AllOf => _.all_of.deinit(alloc),
            .AnyOf => _.any_of.deinit(alloc),
        }
    }
}

/// Discriminant for `RefOrSchema`.
pub enum RefOrSchemaKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Schema`.
pub struct RefOrSchema {
    pub kind: RefOrSchemaKind = RefOrSchemaKind.T,
    pub ref_val: Ref = .{},
    pub schema_val: Schema = .{},

    pub static fn fromRef(r: Ref): RefOrSchema {
        return RefOrSchema { kind: RefOrSchemaKind.Ref, ref_val: r };
    }

    pub static fn fromSchema(s: Schema): RefOrSchema {
        return RefOrSchema { kind: RefOrSchemaKind.T, schema_val: s };
    }

    pub static fn fromObject(o: Object): RefOrSchema {
        return RefOrSchema.fromSchema(Schema.fromObject(o));
    }

    pub static fn fromArray(a: Array): RefOrSchema {
        return RefOrSchema.fromSchema(Schema.fromArray(a));
    }

    pub static fn fromOneOf(o: OneOf): RefOrSchema {
        return RefOrSchema.fromSchema(Schema.fromOneOf(o));
    }

    pub static fn fromAllOf(o: AllOf): RefOrSchema {
        return RefOrSchema.fromSchema(Schema.fromAllOf(o));
    }

    pub static fn fromAnyOf(o: AnyOf): RefOrSchema {
        return RefOrSchema.fromSchema(Schema.fromAnyOf(o));
    }

    pub fn isRef(): bool {
        return _.kind == RefOrSchemaKind.Ref;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.schema_val.deinit(alloc),
        }
    }
}
