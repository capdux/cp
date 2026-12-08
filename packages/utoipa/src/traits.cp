// Implements utoipa core traits (ToSchema, PartialSchema, ToResponse, IntoResponses,
// IntoParams, Modify, PathTrait, OpenApiTrait), TupleUnit, and primitive/collection
// schema builders mirroring `crates.io/utoipa@6.0.0/src/lib.rs`.

const std = @import("std");
import { HttpMethod, ParameterIn, Number } from "./extensions.cp";
import {
    Type,
    SchemaType,
    KnownFormat,
    SchemaFormat,
    AdditionalProperties,
    Object,
    Array,
    Schema,
    RefOrSchema,
} from "./schema_types.cp";
import { ObjectBuilder, ArrayBuilder } from "./schema_object.cp";
import { empty } from "./schema_composed.cp";
import { RefOrResponse, StatusResponseEntry } from "./response.cp";
import { Parameter, Operation } from "./path.cp";
import { OpenApi, ComponentSchemaEntry } from "./openapi.cp";

// ============================================================================
// Core utoipa Traits (CP Trait Contracts)
// ============================================================================

/// Trait for generating an OpenAPI `OpenApi` specification instance.
pub trait OpenApiTrait {
    fn openapi(alloc: std.mem.Allocator): !OpenApi;
}

/// Trait for types that produce a partial/inline OpenAPI `RefOrSchema`.
pub trait PartialSchema {
    fn schema(alloc: std.mem.Allocator): !RefOrSchema;
}

/// Trait for types that register a named OpenAPI `Schema` component and its dependencies.
pub trait ToSchema {
    fn schemaName(): []const u8;
    fn schema(alloc: std.mem.Allocator): !RefOrSchema;
    fn nestedSchemas(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(ComponentSchemaEntry)): !void;
}

/// Trait for types that produce a single named reusable `RefOrResponse`.
pub trait ToResponse {
    fn responseName(): []const u8;
    fn response(alloc: std.mem.Allocator): !RefOrResponse;
}

/// Trait for types that produce a map of HTTP status codes to `RefOrResponse`.
pub trait IntoResponses {
    fn responses(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(StatusResponseEntry)): !void;
}

/// Trait for types that produce a list of OpenAPI `Parameter` definitions.
pub trait IntoParams {
    fn intoParams(alloc: std.mem.Allocator, default_in: ParameterIn?, out: *std.ArrayListUnmanaged(Parameter)): !void;
}

/// Trait for describing an HTTP endpoint path, methods, and `Operation`.
pub trait PathTrait {
    fn pathStr(): []const u8;
    fn methods(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(HttpMethod)): !void;
    fn operation(alloc: std.mem.Allocator): !Operation;
}

/// Trait allowing runtime mutation of an `OpenApi` specification before serving.
pub trait Modify {
    fn modify(alloc: std.mem.Allocator, doc: *OpenApi): !void;
}

// ============================================================================
// TupleUnit & Type Name Utilities
// ============================================================================

/// Represents the unit type `()` which serializes to `null` in OpenAPI schemas.
pub struct TupleUnit {
    pub static fn schemaName(): []const u8 {
        return "TupleUnit";
    }

    pub static fn schema(): RefOrSchema {
        return RefOrSchema.fromSchema(empty());
    }
}

/// Extract the short unqualified schema name from a qualified type path
/// (strips module prefix before last `.` or `::` and generic parameters after `<`).
pub fn shortSchemaName(full_type_name: []const u8): []const u8 {
    let base = full_type_name;
    if (lt_idx := std.mem.indexOfScalar(u8, base, '<')) {
        base = base[0..lt_idx];
    }
    if (colon_idx := std.mem.lastIndexOf(u8, base, "::")) {
        base = base[colon_idx + 2 ..];
    }
    if (dot_idx := std.mem.lastIndexOfScalar(u8, base, '.')) {
        base = base[dot_idx + 1 ..];
    }
    return base;
}

/// Apply a modifier function callback to an `OpenApi` document in place.
pub fn applyModifier(
    alloc: std.mem.Allocator,
    doc: *OpenApi,
    modifier: *const fn (std.mem.Allocator, *OpenApi) anyerror!void,
): !void {
    try modifier(alloc, doc);
}

// ============================================================================
// Primitive & Built-In Type Schema Builders (from utoipa/src/lib.rs)
// ============================================================================

/// Schema for signed 8-bit integer (`i8`).
pub fn schemaForI8(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.Int8))
        .toRefOr();
}

/// Schema for signed 16-bit integer (`i16`).
pub fn schemaForI16(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.Int16))
        .toRefOr();
}

/// Schema for signed 32-bit integer (`i32`).
pub fn schemaForI32(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.Int32))
        .toRefOr();
}

/// Schema for signed 64-bit integer (`i64`).
pub fn schemaForI64(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.Int64))
        .toRefOr();
}

/// Schema for signed 128-bit integer (`i128`).
pub fn schemaForI128(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .toRefOr();
}

/// Schema for signed pointer-sized integer (`isize`).
pub fn schemaForIsize(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .toRefOr();
}

/// Schema for unsigned 8-bit integer (`u8`) with `minimum: 0`.
pub fn schemaForU8(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.UInt8))
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for unsigned 16-bit integer (`u16`) with `minimum: 0`.
pub fn schemaForU16(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.UInt16))
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for unsigned 32-bit integer (`u32`) with `minimum: 0`.
pub fn schemaForU32(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.UInt32))
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for unsigned 64-bit integer (`u64`) with `minimum: 0`.
pub fn schemaForU64(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .format(SchemaFormat.fromKnown(KnownFormat.UInt64))
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for unsigned 128-bit integer (`u128`) with `minimum: 0`.
pub fn schemaForU128(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for unsigned pointer-sized integer (`usize`) with `minimum: 0`.
pub fn schemaForUsize(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Integer)
        .minimum(Number.fromUInt(0))
        .toRefOr();
}

/// Schema for 32-bit floating-point number (`f32`).
pub fn schemaForF32(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Number)
        .format(SchemaFormat.fromKnown(KnownFormat.Float))
        .toRefOr();
}

/// Schema for 64-bit floating-point number (`f64`).
pub fn schemaForF64(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Number)
        .format(SchemaFormat.fromKnown(KnownFormat.Double))
        .toRefOr();
}

/// Schema for boolean (`bool`).
pub fn schemaForBool(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.Boolean)
        .toRefOr();
}

/// Schema for UTF-8 string (`string` / `[]const u8`).
pub fn schemaForString(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .toRefOr();
}

/// Schema for single Unicode character (`char`, `minLength: 1`, `maxLength: 1`).
pub fn schemaForChar(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .minLength(1)
        .maxLength(1)
        .toRefOr();
}

/// Schema for arbitrary JSON value (`serde_json::Value` / `JsonValue` -> `{}`).
pub fn schemaForJsonValue(): RefOrSchema {
    return ObjectBuilder.new()
        .schemaType(SchemaType.any())
        .toRefOr();
}

/// Schema for UUID string (`format: "uuid"`).
pub fn schemaForUuid(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Uuid))
        .toRefOr();
}

/// Schema for ULID string (`format: "ulid"`).
pub fn schemaForUlid(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Ulid))
        .toRefOr();
}

/// Schema for RFC 3339 date string (`format: "date"`).
pub fn schemaForDate(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Date))
        .toRefOr();
}

/// Schema for RFC 3339 date-time string (`format: "date-time"`).
pub fn schemaForDateTime(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.DateTime))
        .toRefOr();
}

/// Schema for URI string (`format: "uri"`).
pub fn schemaForUri(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Uri))
        .toRefOr();
}

/// Schema for email address string (`format: "email"`).
pub fn schemaForEmail(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Email))
        .toRefOr();
}

/// Schema for IPv4 address string (`format: "ipv4"`).
pub fn schemaForIpv4(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Ipv4))
        .toRefOr();
}

/// Schema for IPv6 address string (`format: "ipv6"`).
pub fn schemaForIpv6(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Ipv6))
        .toRefOr();
}

/// Schema for binary octet stream (`format: "binary"`).
pub fn schemaForBinary(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Binary))
        .toRefOr();
}

/// Schema for base64-encoded bytes (`format: "byte"`).
pub fn schemaForByte(): RefOrSchema {
    return ObjectBuilder.new()
        .withType(Type.String)
        .format(SchemaFormat.fromKnown(KnownFormat.Byte))
        .toRefOr();
}

/// Schema for `Option<T>` wrapping a primitive `Type` as `["<type>", "null"]`.
pub fn schemaForOptionPrimitive(alloc: std.mem.Allocator, inner_type: Type): !RefOrSchema {
    return ObjectBuilder.new()
        .schemaType(try SchemaType.nullable(alloc, inner_type))
        .toRefOr();
}

/// Schema for `Vec<T>` / slice `[T]` wrapping an item `RefOrSchema`.
pub fn schemaForArray(alloc: std.mem.Allocator, item_schema: RefOrSchema): !RefOrSchema {
    const arr = try Array.new(alloc, item_schema);
    return RefOrSchema.fromArray(arr);
}

/// Schema for `HashSet<T>` / `BTreeSet<T>` (array with `uniqueItems: true`).
pub fn schemaForSet(alloc: std.mem.Allocator, item_schema: RefOrSchema): !RefOrSchema {
    const ab = try ArrayBuilder.new()
        .itemsSchema(alloc, item_schema);
    return ab.uniqueItems(true).toRefOr();
}

/// Schema for `HashMap<String, V>` / `BTreeMap<String, V>` (object with `additionalProperties`).
pub fn schemaForMap(alloc: std.mem.Allocator, value_schema: RefOrSchema): !RefOrSchema {
    const ap = try AdditionalProperties.fromRefOr(alloc, value_schema);
    const ob = try ObjectBuilder.new()
        .withType(Type.Object)
        .additionalProperties(alloc, ap);
    return ob.toRefOr();
}

/// Schema for a free-form map (`additionalProperties: true`).
pub fn schemaForFreeFormMap(alloc: std.mem.Allocator): !RefOrSchema {
    const ob = try ObjectBuilder.new()
        .withType(Type.Object)
        .additionalProperties(alloc, AdditionalProperties.fromFreeForm(true));
    return ob.toRefOr();
}
