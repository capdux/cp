// RFC 7049 Section 6 — CBOR Diagnostic Notation formatter & CBOR-to-JSON
// conversion helpers for `Value` and raw CBOR byte slices.

const std = @import("std");
import { CborError } from "./error.cp";
import { Value } from "./value.cp";
import { fromSlice } from "./de.cp";

/// Formats a dynamic `Value` into RFC 7049 Section 6 Diagnostic Notation
/// (e.g. `1(1363896240)`, `h'010203'`, `{"a": 1, "b": [2, 3]}`, `NaN`, `Infinity`).
export fn toDiagnosticNotation(alloc: std.mem.Allocator, val: *const Value) -> ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try writeDiagnostic(alloc, &out, val);
    return out.toOwnedSlice(alloc) catch return CborError.OutOfMemory;
}

/// Decodes raw CBOR `bytes` and formats them in RFC 7049 Diagnostic Notation.
export fn formatCborBytesDiagnostic(alloc: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    let val = try fromSlice(Value, alloc, bytes);
    defer val.deinit(alloc);
    return try toDiagnosticNotation(alloc, &val);
}

/// Converts a dynamic CBOR `Value` into a UTF-8 JSON string (per RFC 7049 §4.1:
/// byte strings encoded as base64url/hex strings, tags unwrapped, non-finite
/// floats mapped to `null`, non-string map keys stringified).
export fn toJsonString(alloc: std.mem.Allocator, val: *const Value) -> ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try writeJson(alloc, &out, val);
    return out.toOwnedSlice(alloc) catch return CborError.OutOfMemory;
}

fn writeDiagnostic(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: *const Value,
) -> !void {
    switch (val.*) {
        .Null => appendStr(alloc, out, "null") catch return CborError.OutOfMemory,
        .Bool => |b| appendStr(alloc, out, if (b) "true" else "false") catch return CborError.OutOfMemory,
        .Integer => |n| {
            let buf: [48]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable;
            appendStr(alloc, out, s) catch return CborError.OutOfMemory;
        },
        .Float => |f| {
            if (std.math.isNan(f)) {
                appendStr(alloc, out, "NaN") catch return CborError.OutOfMemory;
            } else if (std.math.isPositiveInf(f)) {
                appendStr(alloc, out, "Infinity") catch return CborError.OutOfMemory;
            } else if (std.math.isNegativeInf(f)) {
                appendStr(alloc, out, "-Infinity") catch return CborError.OutOfMemory;
            } else {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{f}) catch unreachable;
                appendStr(alloc, out, s) catch return CborError.OutOfMemory;
                if (std.mem.indexOfScalar(u8, s, '.') == null and
                    std.mem.indexOfScalar(u8, s, 'e') == null and
                    std.mem.indexOfScalar(u8, s, 'E') == null)
                {
                    appendStr(alloc, out, ".0") catch return CborError.OutOfMemory;
                }
            }
        },
        .Bytes => |bytes| {
            appendStr(alloc, out, "h'") catch return CborError.OutOfMemory;
            const hex = "0123456789abcdef";
            for (i of 0..bytes.len) {
                const b = bytes[i];
                const pair: [2]u8 = [ hex[(b >> 4) & 0x0f], hex[b & 0x0f] ];
                appendStr(alloc, out, &pair) catch return CborError.OutOfMemory;
            }
            appendByte(alloc, out, '\'') catch return CborError.OutOfMemory;
        },
        .Text => |text| {
            try writeQuotedString(alloc, out, text);
        },
        .Array => |arr| {
            appendByte(alloc, out, '[') catch return CborError.OutOfMemory;
            for (i of 0..arr.len) {
                if (i > 0) appendStr(alloc, out, ", ") catch return CborError.OutOfMemory;
                try writeDiagnostic(alloc, out, &arr[i]);
            }
            appendByte(alloc, out, ']') catch return CborError.OutOfMemory;
        },
        .Map => |entries| {
            appendByte(alloc, out, '{') catch return CborError.OutOfMemory;
            for (i of 0..entries.len) {
                if (i > 0) appendStr(alloc, out, ", ") catch return CborError.OutOfMemory;
                try writeDiagnostic(alloc, out, &entries[i].key);
                appendStr(alloc, out, ": ") catch return CborError.OutOfMemory;
                try writeDiagnostic(alloc, out, &entries[i].value);
            }
            appendByte(alloc, out, '}') catch return CborError.OutOfMemory;
        },
        .Tag => |entry| {
            let buf: [32]u8 = undefined;
            const t_str = std.fmt.bufPrint(&buf, "{d}(", .{entry.tag}) catch unreachable;
            appendStr(alloc, out, t_str) catch return CborError.OutOfMemory;
            try writeDiagnostic(alloc, out, &entry.value);
            appendByte(alloc, out, ')') catch return CborError.OutOfMemory;
        },
    }
}

fn writeJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: *const Value,
) -> !void {
    switch (val.*) {
        .Null => appendStr(alloc, out, "null") catch return CborError.OutOfMemory,
        .Bool => |b| appendStr(alloc, out, if (b) "true" else "false") catch return CborError.OutOfMemory,
        .Integer => |n| {
            let buf: [48]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{n}) catch unreachable;
            appendStr(alloc, out, s) catch return CborError.OutOfMemory;
        },
        .Float => |f| {
            if (!std.math.isFinite(f)) {
                appendStr(alloc, out, "null") catch return CborError.OutOfMemory;
            } else {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{f}) catch unreachable;
                appendStr(alloc, out, s) catch return CborError.OutOfMemory;
            }
        },
        .Bytes => |bytes| {
            // Represent byte strings as hex string in JSON
            appendByte(alloc, out, '"') catch return CborError.OutOfMemory;
            const hex = "0123456789abcdef";
            for (i of 0..bytes.len) {
                const b = bytes[i];
                const pair: [2]u8 = [ hex[(b >> 4) & 0x0f], hex[b & 0x0f] ];
                appendStr(alloc, out, &pair) catch return CborError.OutOfMemory;
            }
            appendByte(alloc, out, '"') catch return CborError.OutOfMemory;
        },
        .Text => |text| {
            try writeQuotedString(alloc, out, text);
        },
        .Array => |arr| {
            appendByte(alloc, out, '[') catch return CborError.OutOfMemory;
            for (i of 0..arr.len) {
                if (i > 0) appendByte(alloc, out, ',') catch return CborError.OutOfMemory;
                try writeJson(alloc, out, &arr[i]);
            }
            appendByte(alloc, out, ']') catch return CborError.OutOfMemory;
        },
        .Map => |entries| {
            appendByte(alloc, out, '{') catch return CborError.OutOfMemory;
            for (i of 0..entries.len) {
                if (i > 0) appendByte(alloc, out, ',') catch return CborError.OutOfMemory;
                if (txt := entries[i].key.asText()) {
                    try writeQuotedString(alloc, out, txt);
                } else {
                    const k_diag = try toDiagnosticNotation(alloc, &entries[i].key);
                    defer { unsafe { alloc.free(k_diag); } }
                    try writeQuotedString(alloc, out, k_diag);
                }
                appendByte(alloc, out, ':') catch return CborError.OutOfMemory;
                try writeJson(alloc, out, &entries[i].value);
            }
            appendByte(alloc, out, '}') catch return CborError.OutOfMemory;
        },
        .Tag => |entry| {
            try writeJson(alloc, out, &entry.value);
        },
    }
}

fn writeQuotedString(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    text: []const u8,
) -> !void {
    appendByte(alloc, out, '"') catch return CborError.OutOfMemory;
    const hex = "0123456789abcdef";
    for (i of 0..text.len) {
        const c = text[i];
        switch (c) {
            '"' => appendStr(alloc, out, "\\\"") catch return CborError.OutOfMemory,
            '\\' => appendStr(alloc, out, "\\\\") catch return CborError.OutOfMemory,
            '\n' => appendStr(alloc, out, "\\n") catch return CborError.OutOfMemory,
            '\r' => appendStr(alloc, out, "\\r") catch return CborError.OutOfMemory,
            '\t' => appendStr(alloc, out, "\\t") catch return CborError.OutOfMemory,
            0x08 => appendStr(alloc, out, "\\b") catch return CborError.OutOfMemory,
            0x0c => appendStr(alloc, out, "\\f") catch return CborError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) & 0x0f], hex[c & 0x0f] ];
                    appendStr(alloc, out, &esc) catch return CborError.OutOfMemory;
                } else {
                    appendByte(alloc, out, c) catch return CborError.OutOfMemory;
                }
            },
        }
    }
    appendByte(alloc, out, '"') catch return CborError.OutOfMemory;
}

fn appendStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8) -> !void {
    try out.appendSlice(alloc, s);
}

fn appendByte(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), b: u8) -> !void {
    try out.append(alloc, b);
}
