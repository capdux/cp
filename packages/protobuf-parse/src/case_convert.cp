// case_convert.cp — Protobuf identifier case conversion utilities (JSON interop)
// Ported from crates.io/protobuf-parse@3.7.2 src/case_convert.rs

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Converts a snake_case or mixed identifier to UpperCamelCase (PascalCase),
/// matching Google Protobuf's `camel_case` rules.
pub fn camelCase(allocator: std.mem.Allocator, input: []const u8): []u8! {
    let result = OwnedBytes.init(allocator);
    try result.reserve(input.len);

    let capitalize_next: bool = true;
    for (c of input) {
        if (c == '_') {
            capitalize_next = true;
        } else if (capitalize_next) {
            try result.appendByte(std.ascii.toUpper(c));
            capitalize_next = false;
        } else {
            try result.appendByte(c);
        }
    }
    return try result.toOwnedSlice();
}

/// Converts an identifier to lowerCamelCase (used for Protobuf JSON field names),
/// matching Google Protobuf's `ToJsonName` algorithm.
pub fn jsonName(allocator: std.mem.Allocator, input: []const u8): []u8! {
    let result = OwnedBytes.init(allocator);
    try result.reserve(input.len);

    let capitalize_next: bool = false;
    for (c of input) {
        if (c == '_') {
            capitalize_next = true;
        } else if (capitalize_next) {
            try result.appendByte(std.ascii.toUpper(c));
            capitalize_next = false;
        } else {
            try result.appendByte(c);
        }
    }
    return try result.toOwnedSlice();
}

/// Converts a CamelCase or mixed identifier to snake_case,
/// matching `protobuf_parse::snake_case`.
pub fn snakeCase(allocator: std.mem.Allocator, input: []const u8): []u8! {
    let result = OwnedBytes.init(allocator);
    try result.reserve(input.len + 4);

    let last_lower: bool = false;
    for (c of input) {
        if (std.ascii.isUpper(c) and last_lower) {
            try result.appendByte('_');
        }
        try result.appendByte(std.ascii.toLower(c));
        last_lower = std.ascii.isLower(c);
    }
    return try result.toOwnedSlice();
}

/// Checks if a byte is a valid ASCII identifier start character (`[A-Za-z_]`).
pub fn isIdentStart(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_';
}

/// Checks if a byte is a valid ASCII identifier continuation character (`[A-Za-z0-9_]`).
pub fn isIdentContinue(c: u8): bool {
    return isIdentStart(c) or (c >= '0' and c <= '9');
}

/// Validates that a string is a syntactically valid protobuf simple identifier.
pub fn isValidIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    if (!isIdentStart(s[0])) return false;
    for (c of s[1..]) {
        if (!isIdentContinue(c)) return false;
    }
    return true;
}

/// Formats a map entry message name from a map field name according to Protobuf spec:
/// `camelCase(field_name) + "Entry"`.
pub fn mapEntryMessageName(allocator: std.mem.Allocator, field_name: []const u8): []u8! {
    const camel = try camelCase(allocator, field_name);
    defer { unsafe { allocator.free(camel); } }
    const suffix = "Entry";
    let out = try unsafe { allocator.alloc(u8, camel.len + suffix.len) };
    @memcpy(out[0..camel.len], camel);
    @memcpy(out[camel.len..], suffix);
    return out;
}

/// Formats a synthetic oneof name for a proto3 `optional` field: `"_" + field_name`.
pub fn syntheticOneofName(allocator: std.mem.Allocator, field_name: []const u8): []u8! {
    let out = try unsafe { allocator.alloc(u8, field_name.len + 1) };
    out[0] = '_';
    @memcpy(out[1..], field_name);
    return out;
}
