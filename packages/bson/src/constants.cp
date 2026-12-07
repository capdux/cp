// BSON 1.1 specification constants, type identifiers, and binary subtypes.
// Mirrors upstream `src/constants.ts`.
const std = @import("std");

pub const MAX_BSON_SIZE: usize = 16 * 1024 * 1024;
pub const MIN_BSON_DOCUMENT_SIZE: usize = 5;

pub const BSON_INT32_MAX: i64 = 0x7FFFFFFF;
pub const BSON_INT32_MIN: i64 = -0x80000000;
pub const BSON_INT64_MAX: i64 = 9223372036854775807;
pub const BSON_INT64_MIN: i64 = -9223372036854775808;

/// Maximum and minimum safe integer representable exactly in IEEE-754 f64.
pub const JS_INT_MAX: i64 = 0x20000000000000;
pub const JS_INT_MIN: i64 = -0x20000000000000;

/// BSON element type bytes (BSON Specification v1.1).
pub const BSON_DATA_NUMBER: u8 = 1;
pub const BSON_DATA_STRING: u8 = 2;
pub const BSON_DATA_OBJECT: u8 = 3;
pub const BSON_DATA_ARRAY: u8 = 4;
pub const BSON_DATA_BINARY: u8 = 5;
pub const BSON_DATA_UNDEFINED: u8 = 6;
pub const BSON_DATA_OID: u8 = 7;
pub const BSON_DATA_BOOLEAN: u8 = 8;
pub const BSON_DATA_DATE: u8 = 9;
pub const BSON_DATA_NULL: u8 = 10;
pub const BSON_DATA_REGEXP: u8 = 11;
pub const BSON_DATA_DBPOINTER: u8 = 12;
pub const BSON_DATA_CODE: u8 = 13;
pub const BSON_DATA_SYMBOL: u8 = 14;
pub const BSON_DATA_CODE_W_SCOPE: u8 = 15;
pub const BSON_DATA_INT: u8 = 16;
pub const BSON_DATA_TIMESTAMP: u8 = 17;
pub const BSON_DATA_LONG: u8 = 18;
pub const BSON_DATA_DECIMAL128: u8 = 19;
pub const BSON_DATA_MIN_KEY: u8 = 0xFF;
pub const BSON_DATA_MAX_KEY: u8 = 0x7F;

/// BSON Binary subtype constants.
pub const BSON_BINARY_SUBTYPE_DEFAULT: u8 = 0;
pub const BSON_BINARY_SUBTYPE_FUNCTION: u8 = 1;
pub const BSON_BINARY_SUBTYPE_BYTE_ARRAY: u8 = 2;
pub const BSON_BINARY_SUBTYPE_UUID_OLD: u8 = 3;
pub const BSON_BINARY_SUBTYPE_UUID: u8 = 4;
pub const BSON_BINARY_SUBTYPE_MD5: u8 = 5;
pub const BSON_BINARY_SUBTYPE_ENCRYPTED: u8 = 6;
pub const BSON_BINARY_SUBTYPE_COLUMN: u8 = 7;
pub const BSON_BINARY_SUBTYPE_SENSITIVE: u8 = 8;
pub const BSON_BINARY_SUBTYPE_VECTOR: u8 = 9;
pub const BSON_BINARY_SUBTYPE_USER_DEFINED: u8 = 128;

/// BSON Binary Vector element data types (subtype 9).
pub const BSON_VECTOR_TYPE_INT8: u8 = 0x03;
pub const BSON_VECTOR_TYPE_FLOAT32: u8 = 0x27;
pub const BSON_VECTOR_TYPE_PACKED_BIT: u8 = 0x10;

/// Strongly-typed BSON element type enum.
pub const BSONType = enum(u8) {
    double = 1,
    string = 2,
    object = 3,
    array = 4,
    binData = 5,
    undefined_type = 6,
    objectId = 7,
    bool_type = 8,
    date = 9,
    null_type = 10,
    regex = 11,
    dbPointer = 12,
    javascript = 13,
    symbol = 14,
    javascriptWithScope = 15,
    int = 16,
    timestamp = 17,
    long = 18,
    decimal = 19,
    minKey = 0xFF,
    maxKey = 0x7F,

    pub static fn fromByte(b: u8): BSONType? {
        return switch (b) {
            1 => .double,
            2 => .string,
            3 => .object,
            4 => .array,
            5 => .binData,
            6 => .undefined_type,
            7 => .objectId,
            8 => .bool_type,
            9 => .date,
            10 => .null_type,
            11 => .regex,
            12 => .dbPointer,
            13 => .javascript,
            14 => .symbol,
            15 => .javascriptWithScope,
            16 => .int,
            17 => .timestamp,
            18 => .long,
            19 => .decimal,
            0xFF => .minKey,
            0x7F => .maxKey,
            else => null,
        };
    }

    pub fn toByte(): u8 {
        return @intFromEnum(_.*);
    }

    pub fn name(): []const u8 {
        return switch (_.*) {
            .double => "double",
            .string => "string",
            .object => "object",
            .array => "array",
            .binData => "binData",
            .undefined_type => "undefined",
            .objectId => "objectId",
            .bool_type => "bool",
            .date => "date",
            .null_type => "null",
            .regex => "regex",
            .dbPointer => "dbPointer",
            .javascript => "javascript",
            .symbol => "symbol",
            .javascriptWithScope => "javascriptWithScope",
            .int => "int",
            .timestamp => "timestamp",
            .long => "long",
            .decimal => "decimal",
            .minKey => "minKey",
            .maxKey => "maxKey",
        };
    }

    /// Return true if this BSON type has a fixed wire size (excluding key).
    pub fn fixedByteSize(): usize? {
        return switch (_.*) {
            .double, .date, .timestamp, .long => 8,
            .int => 4,
            .bool_type => 1,
            .objectId => 12,
            .decimal => 16,
            .null_type, .undefined_type, .minKey, .maxKey => 0,
            else => null,
        };
    }
};

/// Return true if `b` is a valid BSON element type byte.
pub fn isValidBSONTypeByte(b: u8): bool {
    return BSONType.fromByte(b) != null;
}

/// Return true if `sub_type` is a standard or user-defined BSON binary subtype.
pub fn isKnownBinarySubtype(sub_type: u8): bool {
    return sub_type <= BSON_BINARY_SUBTYPE_VECTOR or sub_type >= BSON_BINARY_SUBTYPE_USER_DEFINED;
}
