// packages/utoipa-gen/src/schema_catalog.cp — Comprehensive Rust/CP/Ecosystem type-to-OpenAPI catalog
// Covers std, core, alloc, chrono, time, jiff, uuid, ulid, url, rust_decimal, bson, ipnet, bytes, serde_json

import { TextBuf, strEq } from "./text_buf.cp";
import { SchemaTypeKind, schemaTypeKindName, KnownFormat, knownFormatName } from "./schema_type.cp";

/// Rich catalog entry describing how a known ecosystem type maps to OpenAPI 3.1 JSON Schema.
pub struct TypeCatalogEntry {
    pub rust_name: string;
    pub schema_type: SchemaTypeKind;
    pub format: KnownFormat;
    pub has_min: bool;
    pub min_val: i64;
    pub has_max: bool;
    pub max_val: i64;
    pub example: string;
    pub description: string;
}

/// Looks up a standard or ecosystem type name in the comprehensive utoipa-gen type catalog.
pub fn lookupTypeCatalog(type_name: string): TypeCatalogEntry? {
    // Signed integers
    if (strEq(type_name, "i8")) {
        return TypeCatalogEntry { rust_name: "i8", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int8, has_min: true, min_val: -128, has_max: true, max_val: 127, example: "42", description: "8-bit signed integer" };
    }
    if (strEq(type_name, "i16")) {
        return TypeCatalogEntry { rust_name: "i16", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int16, has_min: true, min_val: -32768, has_max: true, max_val: 32767, example: "1024", description: "16-bit signed integer" };
    }
    if (strEq(type_name, "i32")) {
        return TypeCatalogEntry { rust_name: "i32", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int32, has_min: true, min_val: -2147483648, has_max: true, max_val: 2147483647, example: "100000", description: "32-bit signed integer" };
    }
    if (strEq(type_name, "i64") || strEq(type_name, "isize")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int64, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "9007199254740991", description: "64-bit signed integer" };
    }
    if (strEq(type_name, "i128")) {
        return TypeCatalogEntry { rust_name: "i128", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int64, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "0", description: "128-bit signed integer" };
    }

    // Unsigned integers
    if (strEq(type_name, "u8")) {
        return TypeCatalogEntry { rust_name: "u8", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt8, has_min: true, min_val: 0, has_max: true, max_val: 255, example: "255", description: "8-bit unsigned integer" };
    }
    if (strEq(type_name, "u16")) {
        return TypeCatalogEntry { rust_name: "u16", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt16, has_min: true, min_val: 0, has_max: true, max_val: 65535, example: "8080", description: "16-bit unsigned integer" };
    }
    if (strEq(type_name, "u32")) {
        return TypeCatalogEntry { rust_name: "u32", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt32, has_min: true, min_val: 0, has_max: true, max_val: 4294967295, example: "1000", description: "32-bit unsigned integer" };
    }
    if (strEq(type_name, "u64") || strEq(type_name, "usize") || strEq(type_name, "u128")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt64, has_min: true, min_val: 0, has_max: false, max_val: 0, example: "1000000", description: "Unsigned integer" };
    }

    // NonZero integers
    if (strEq(type_name, "NonZeroU8")) {
        return TypeCatalogEntry { rust_name: "NonZeroU8", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt8, has_min: true, min_val: 1, has_max: true, max_val: 255, example: "1", description: "Non-zero 8-bit unsigned integer" };
    }
    if (strEq(type_name, "NonZeroU16")) {
        return TypeCatalogEntry { rust_name: "NonZeroU16", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt16, has_min: true, min_val: 1, has_max: true, max_val: 65535, example: "1", description: "Non-zero 16-bit unsigned integer" };
    }
    if (strEq(type_name, "NonZeroU32")) {
        return TypeCatalogEntry { rust_name: "NonZeroU32", schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt32, has_min: true, min_val: 1, has_max: true, max_val: 4294967295, example: "1", description: "Non-zero 32-bit unsigned integer" };
    }
    if (strEq(type_name, "NonZeroU64") || strEq(type_name, "NonZeroUsize")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.Integer, format: KnownFormat.UInt64, has_min: true, min_val: 1, has_max: false, max_val: 0, example: "1", description: "Non-zero unsigned integer" };
    }
    if (strEq(type_name, "NonZeroI8")) {
        return TypeCatalogEntry { rust_name: "NonZeroI8", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int8, has_min: true, min_val: -128, has_max: true, max_val: 127, example: "1", description: "Non-zero 8-bit signed integer" };
    }
    if (strEq(type_name, "NonZeroI16")) {
        return TypeCatalogEntry { rust_name: "NonZeroI16", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int16, has_min: true, min_val: -32768, has_max: true, max_val: 32767, example: "1", description: "Non-zero 16-bit signed integer" };
    }
    if (strEq(type_name, "NonZeroI32")) {
        return TypeCatalogEntry { rust_name: "NonZeroI32", schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int32, has_min: true, min_val: -2147483648, has_max: true, max_val: 2147483647, example: "1", description: "Non-zero 32-bit signed integer" };
    }
    if (strEq(type_name, "NonZeroI64") || strEq(type_name, "NonZeroIsize")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.Integer, format: KnownFormat.Int64, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "1", description: "Non-zero signed integer" };
    }

    // Floating-point
    if (strEq(type_name, "f32")) {
        return TypeCatalogEntry { rust_name: "f32", schema_type: SchemaTypeKind.Number, format: KnownFormat.Float, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "3.14", description: "32-bit IEEE 754 float" };
    }
    if (strEq(type_name, "f64")) {
        return TypeCatalogEntry { rust_name: "f64", schema_type: SchemaTypeKind.Number, format: KnownFormat.Double, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "3.14159265358979", description: "64-bit IEEE 754 double" };
    }

    // Boolean & Strings
    if (strEq(type_name, "bool")) {
        return TypeCatalogEntry { rust_name: "bool", schema_type: SchemaTypeKind.Boolean, format: KnownFormat.None, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "true", description: "Boolean value" };
    }
    if (strEq(type_name, "String") || strEq(type_name, "str") || strEq(type_name, "string") || strEq(type_name, "CompactString") || strEq(type_name, "SmolStr") || strEq(type_name, "PathBuf") || strEq(type_name, "Path")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.None, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "example", description: "UTF-8 string" };
    }
    if (strEq(type_name, "char")) {
        return TypeCatalogEntry { rust_name: "char", schema_type: SchemaTypeKind.String, format: KnownFormat.None, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "a", description: "Single Unicode scalar value" };
    }

    // Binary / Bytes
    if (strEq(type_name, "Bytes") || strEq(type_name, "BytesMut")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Binary, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "", description: "Binary byte sequence" };
    }

    // Date / Time (chrono, time, jiff)
    if (strEq(type_name, "DateTime") || strEq(type_name, "NaiveDateTime") || strEq(type_name, "OffsetDateTime") || strEq(type_name, "PrimitiveDateTime") || strEq(type_name, "Timestamp") || strEq(type_name, "Zoned")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.DateTime, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "2025-01-15T12:30:00Z", description: "RFC 3339 date-time" };
    }
    if (strEq(type_name, "NaiveDate") || strEq(type_name, "Date")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Date, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "2025-01-15", description: "RFC 3339 full-date" };
    }
    if (strEq(type_name, "NaiveTime") || strEq(type_name, "Time")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Time, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "12:30:00", description: "RFC 3339 full-time" };
    }
    if (strEq(type_name, "Duration") || strEq(type_name, "Span")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Duration, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "PT30S", description: "ISO 8601 duration" };
    }

    // Identifiers & Network
    if (strEq(type_name, "Uuid")) {
        return TypeCatalogEntry { rust_name: "Uuid", schema_type: SchemaTypeKind.String, format: KnownFormat.Uuid, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "550e8400-e29b-41d4-a716-446655440000", description: "RFC 4122 UUID" };
    }
    if (strEq(type_name, "Ulid")) {
        return TypeCatalogEntry { rust_name: "Ulid", schema_type: SchemaTypeKind.String, format: KnownFormat.Ulid, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "01ARZ3NDEKTSV4RRFFQ69G5FAV", description: "Universally Unique Lexicographically Sortable Identifier" };
    }
    if (strEq(type_name, "Url") || strEq(type_name, "Uri")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Uri, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "https://example.com", description: "RFC 3986 URI" };
    }
    if (strEq(type_name, "Ipv4Addr") || strEq(type_name, "Ipv4Net")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Ipv4, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "192.0.2.1", description: "IPv4 address" };
    }
    if (strEq(type_name, "Ipv6Addr") || strEq(type_name, "Ipv6Net") || strEq(type_name, "IpAddr") || strEq(type_name, "IpNet")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Ipv6, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "2001:db8::1", description: "IP address" };
    }
    if (strEq(type_name, "Decimal") || strEq(type_name, "BigDecimal")) {
        return TypeCatalogEntry { rust_name: type_name, schema_type: SchemaTypeKind.String, format: KnownFormat.Decimal, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "123.45", description: "Arbitrary precision decimal" };
    }
    if (strEq(type_name, "ObjectId")) {
        return TypeCatalogEntry { rust_name: "ObjectId", schema_type: SchemaTypeKind.String, format: KnownFormat.None, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "507f1f77bcf86cd799439011", description: "MongoDB BSON ObjectId" };
    }
    if (strEq(type_name, "Value")) {
        return TypeCatalogEntry { rust_name: "Value", schema_type: SchemaTypeKind.Object, format: KnownFormat.None, has_min: false, min_val: 0, has_max: false, max_val: 0, example: "{}", description: "Arbitrary JSON value" };
    }
    return null;
}

/// Emits a JSON Schema object directly from a `TypeCatalogEntry`.
pub fn emitCatalogEntryJson(entry: TypeCatalogEntry, out: *TextBuf) {
    out.pushStr("{\"type\": ");
    out.pushJsonString(schemaTypeKindName(entry.schema_type));
    if (entry.format != KnownFormat.None) {
        out.pushJsonKvStr("format", knownFormatName(entry.format), true);
    }
    if (entry.has_min) {
        out.pushJsonKvI64("minimum", entry.min_val, true);
    }
    if (entry.has_max) {
        out.pushJsonKvI64("maximum", entry.max_val, true);
    }
    if (entry.example.len > 0) {
        out.pushJsonKvStr("example", entry.example, true);
    }
    out.pushStr("}");
}
