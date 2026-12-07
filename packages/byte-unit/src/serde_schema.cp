// Copyright Magic Len / byte-unit authors
// SPDX-License-Identifier: MIT
// Serde, JSON Schema (schemars), and HTTP Form/Param (rocket) support for byte-unit@5.2.6

const std = @import("std");
import { trimAsciiWhitespace } from "./common.cp";
import { ParseError, UnitParseError } from "./errors.cp";
import { Unit, UnitType, UnitParseResult } from "./unit.cp";
import { Byte, AdjustedByte, ByteParseResult, AdjustedByteParseResult } from "./byte.cp";
import { Bit, AdjustedBit, BitParseResult, AdjustedBitParseResult } from "./bit.cp";
import { Byte64, AdjustedByte64, Byte64ParseResult } from "./byte64.cp";
import { Bit64, AdjustedBit64, Bit64ParseResult } from "./bit64.cp";

// =============================================================================
// JSON Schema descriptors (mirrors `schemars_traits.rs` across byte/bit/adjusted)
// =============================================================================

/// Metadata describing the JSON Schema for a `byte-unit` type.
pub struct JsonSchemaInfo {
    pub schema_name: []const u8,
    pub description: []const u8,
    pub accepts_integer: bool,
    pub accepts_string: bool,
    pub pattern: []const u8,
    pub minimum: u64,

    /// Emits a JSON Schema object string for this descriptor.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        if (_.accepts_integer && _.accepts_string) {
            return try std.fmt.allocPrint(
                allocator,
                "{{\"title\":\"{s}\",\"description\":\"{s}\",\"oneOf\":[{{\"type\":\"integer\",\"minimum\":{d}}},{{\"type\":\"string\",\"pattern\":\"{s}\"}}]}}",
                .{ _.schema_name, _.description, _.minimum, _.pattern },
            );
        }
        return try std.fmt.allocPrint(
            allocator,
            "{{\"title\":\"{s}\",\"description\":\"{s}\",\"type\":\"string\",\"pattern\":\"{s}\"}}",
            .{ _.schema_name, _.description, _.pattern },
        );
    }
}

/// Returns the JSON Schema descriptor for `Byte` (mirrors `JsonSchema for Byte`).
pub fn byteJsonSchema(): JsonSchemaInfo {
    return JsonSchemaInfo {
        schema_name: "Byte",
        description: "A byte size represented as a non-negative integer or human-readable byte string (e.g. '10 MiB', '50.84 MB').",
        accepts_integer: true,
        accepts_string: true,
        pattern: "^[0-9]+(\\.[0-9]+)?\\s*([KMGTPEZY]i?)?[Bb]?(its?)?$",
        minimum: 0,
    };
}

/// Returns the JSON Schema descriptor for `AdjustedByte` (mirrors `JsonSchema for AdjustedByte`).
pub fn adjustedByteJsonSchema(): JsonSchemaInfo {
    return JsonSchemaInfo {
        schema_name: "AdjustedByte",
        description: "A human-readable byte size with an associated unit (e.g. '125.952 KB').",
        accepts_integer: true,
        accepts_string: true,
        pattern: "^[0-9]+(\\.[0-9]+)?\\s*([KMGTPEZY]i?)?[Bb]?(its?)?$",
        minimum: 0,
    };
}

/// Returns the JSON Schema descriptor for `Bit` (mirrors `JsonSchema for Bit`).
pub fn bitJsonSchema(): JsonSchemaInfo {
    return JsonSchemaInfo {
        schema_name: "Bit",
        description: "A bit size represented as a non-negative integer or human-readable bit string (e.g. '123 Kib', '10 Mb').",
        accepts_integer: true,
        accepts_string: true,
        pattern: "^[0-9]+(\\.[0-9]+)?\\s*([KMGTPEZY]i?)?[Bb]?(its?)?$",
        minimum: 0,
    };
}

/// Returns the JSON Schema descriptor for `AdjustedBit` (mirrors `JsonSchema for AdjustedBit`).
pub fn adjustedBitJsonSchema(): JsonSchemaInfo {
    return JsonSchemaInfo {
        schema_name: "AdjustedBit",
        description: "A human-readable bit size with an associated unit (e.g. '125.952 Kb').",
        accepts_integer: true,
        accepts_string: true,
        pattern: "^[0-9]+(\\.[0-9]+)?\\s*([KMGTPEZY]i?)?[Bb]?(its?)?$",
        minimum: 0,
    };
}

/// Returns the JSON Schema descriptor for `Unit`.
pub fn unitJsonSchema(): JsonSchemaInfo {
    return JsonSchemaInfo {
        schema_name: "Unit",
        description: "A byte or bit unit suffix (e.g. 'B', 'KB', 'MiB', 'b', 'Kb', 'Mib').",
        accepts_integer: false,
        accepts_string: true,
        pattern: "^([KMGTPEZY]i?)?[Bb]?(its?)?$",
        minimum: 0,
    };
}

// =============================================================================
// HTTP URL Param & Form Field parsing (mirrors `rocket_traits.rs`)
// =============================================================================

/// Parses a URL path segment or HTTP form field into a `Unit` (case-sensitive, prefers bytes).
pub fn unitFromParam(param: []const u8): UnitParseResult {
    return Unit.fromStr(param);
}

/// Parses a URL path segment or HTTP form field into a `Byte` (case-sensitive).
pub fn byteFromParam(param: []const u8): ByteParseResult {
    return Byte.fromStr(param);
}

/// Parses an HTTP form field into a `Byte` (case-insensitive convenience variant).
pub fn byteFromFormField(field: []const u8): ByteParseResult {
    return Byte.parseStr(field, true);
}

/// Parses a URL path segment or HTTP form field into an `AdjustedByte`.
pub fn adjustedByteFromParam(param: []const u8): AdjustedByteParseResult {
    return AdjustedByte.parseStr(param, false);
}

/// Parses a URL path segment or HTTP form field into a `Bit`.
pub fn bitFromParam(param: []const u8): BitParseResult {
    return Bit.fromStr(param);
}

/// Parses a URL path segment or HTTP form field into an `AdjustedBit`.
pub fn adjustedBitFromParam(param: []const u8): AdjustedBitParseResult {
    return AdjustedBit.parseStr(param);
}

/// Parses a URL path segment or HTTP form field into a `Byte64`.
pub fn byte64FromParam(param: []const u8): Byte64ParseResult {
    return Byte64.fromStr(param);
}

/// Parses a URL path segment or HTTP form field into a `Bit64`.
pub fn bit64FromParam(param: []const u8): Bit64ParseResult {
    return Bit64.fromStr(param);
}

// =============================================================================
// Unified Serde helper wrappers (JSON + compact binary u128 / u64)
// =============================================================================

/// Encodes a `Byte` into a 16-byte big-endian binary buffer (non-human-readable serde format).
pub fn encodeByteBinary(b: Byte): [16]u8 {
    let out: [16]u8 = undefined;
    std.mem.writeInt(u128, &out, b.asU128(), std.builtin.Endian.big);
    return out;
}

/// Decodes a `Byte` from a 16-byte big-endian binary buffer.
pub fn decodeByteBinary(bytes: [16]u8): Byte? {
    const raw = std.mem.readInt(u128, &bytes, std.builtin.Endian.big);
    return Byte.fromU128(raw);
}

/// Encodes a `Bit` into a 16-byte big-endian binary buffer.
pub fn encodeBitBinary(b: Bit): [16]u8 {
    let out: [16]u8 = undefined;
    std.mem.writeInt(u128, &out, b.asU128(), std.builtin.Endian.big);
    return out;
}

/// Decodes a `Bit` from a 16-byte big-endian binary buffer.
pub fn decodeBitBinary(bytes: [16]u8): Bit? {
    const raw = std.mem.readInt(u128, &bytes, std.builtin.Endian.big);
    return Bit.fromU128(raw);
}

/// Encodes a `Byte64` into an 8-byte big-endian binary buffer.
pub fn encodeByte64Binary(b: Byte64): [8]u8 {
    let out: [8]u8 = undefined;
    std.mem.writeInt(u64, &out, b.asU64(), std.builtin.Endian.big);
    return out;
}

/// Decodes a `Byte64` from an 8-byte big-endian binary buffer.
pub fn decodeByte64Binary(bytes: [8]u8): Byte64 {
    return Byte64.fromU64(std.mem.readInt(u64, &bytes, std.builtin.Endian.big));
}

/// Encodes a `Bit64` into an 8-byte big-endian binary buffer.
pub fn encodeBit64Binary(b: Bit64): [8]u8 {
    let out: [8]u8 = undefined;
    std.mem.writeInt(u64, &out, b.asU64(), std.builtin.Endian.big);
    return out;
}

/// Decodes a `Bit64` from an 8-byte big-endian binary buffer.
pub fn decodeBit64Binary(bytes: [8]u8): Bit64 {
    return Bit64.fromU64(std.mem.readInt(u64, &bytes, std.builtin.Endian.big));
}

/// Deserializes a `Byte` from either a JSON string, a JSON integer, or a raw unquoted string.
pub fn deserializeByteFlexible(allocator: std.mem.Allocator, input: []const u8): !Byte {
    const trimmed = trimAsciiWhitespace(input);
    if (trimmed.len == 0) return error.NoValue;
    if (trimmed[0] == '"' || (trimmed[0] >= '0' && trimmed[0] <= '9')) {
        const parsed: Byte? = Byte.deserializeJson(allocator, trimmed) catch null;
        if (b := parsed) return b;
    }
    return switch (Byte.parseStr(trimmed, true)) {
        .ok => |b| b,
        .err => error.InvalidByte,
    };
}

/// Deserializes a `Bit` from either a JSON string, a JSON integer, or a raw unquoted string.
pub fn deserializeBitFlexible(allocator: std.mem.Allocator, input: []const u8): !Bit {
    const trimmed = trimAsciiWhitespace(input);
    if (trimmed.len == 0) return error.NoValue;
    if (trimmed[0] == '"' || (trimmed[0] >= '0' && trimmed[0] <= '9')) {
        const parsed: Bit? = Bit.deserializeJson(allocator, trimmed) catch null;
        if (b := parsed) return b;
    }
    return switch (Bit.parseStr(trimmed)) {
        .ok => |b| b,
        .err => error.InvalidBit,
    };
}
