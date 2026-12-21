// Serialization and deserialization support for `ArcStr` and `Substr`,
// mirroring `arcstr/src/impl_serde.rs` (JSON string encoding/decoding and
// UTF-8 byte visitor helpers).

const std = @import("std");
import { ArcStrError } from "./packed.cp";
import { isValidUtf8 } from "./ops.cp";
import { ArcStr, Substr } from "./arc_str.cp";

/// Visitor helper mirroring `arcstr::impl_serde::StrVisitor`.
pub struct StrVisitor {
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): StrVisitor {
        return StrVisitor { alloc: alloc };
    }

    /// Human-readable expectation description for deserialization errors.
    pub fn expecting(): []const u8 {
        return "a string";
    }

    /// Constructs an `ArcStr` from a UTF-8 string slice.
    pub fn visitStrArc(v: []const u8): ArcStrError!ArcStr {
        return ArcStr.fromUtf8(_.alloc, v);
    }

    /// Constructs an `ArcStr` from raw bytes, validating UTF-8.
    pub fn visitBytesArc(v: []const u8): ArcStrError!ArcStr {
        if (!isValidUtf8(v)) {
            return ArcStrError.InvalidUtf8;
        }
        return ArcStr.fromSlice(_.alloc, v);
    }

    /// Constructs a `Substr` from a UTF-8 string slice.
    pub fn visitStrSubstr(v: []const u8): ArcStrError!Substr {
        const arc = try _.visitStrArc(v);
        return Substr.full(arc);
    }

    /// Constructs a `Substr` from raw bytes, validating UTF-8.
    pub fn visitBytesSubstr(v: []const u8): ArcStrError!Substr {
        const arc = try _.visitBytesArc(v);
        return Substr.full(arc);
    }
}

fn hexNibble(v: u8): u8 {
    if (v < 10) {
        return '0' + v;
    }
    return 'a' + (v - 10);
}

fn parseHexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

/// Serializes a string slice as a JSON string literal (RFC 8259).
pub fn serializeJsonSlice(alloc: std.mem.Allocator, s: []const u8): ArcStrError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    out.append(alloc, '"') catch return ArcStrError.OutOfMemory;
    for (i of 0..s.len) {
        const b = s[i];
        if (b == '"') {
            out.appendSlice(alloc, "\\\"") catch return ArcStrError.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice(alloc, "\\\\") catch return ArcStrError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice(alloc, "\\n") catch return ArcStrError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice(alloc, "\\r") catch return ArcStrError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice(alloc, "\\t") catch return ArcStrError.OutOfMemory;
        } else if (b == 0x08) {
            out.appendSlice(alloc, "\\b") catch return ArcStrError.OutOfMemory;
        } else if (b == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return ArcStrError.OutOfMemory;
        } else if (b < 0x20) {
            const esc: [6]u8 = ['\\', 'u', '0', '0', hexNibble(b >> 4), hexNibble(b & 0x0F)];
            out.appendSlice(alloc, &esc) catch return ArcStrError.OutOfMemory;
        } else {
            out.append(alloc, b) catch return ArcStrError.OutOfMemory;
        }
    }
    out.append(alloc, '"') catch return ArcStrError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return ArcStrError.OutOfMemory;
}

/// Deserializes a JSON string literal (RFC 8259) into an owned UTF-8 byte slice.
pub fn deserializeJsonSlice(alloc: std.mem.Allocator, raw: []const u8): ArcStrError![]u8 {
    if (raw.len < 2 || raw[0] != '"' || raw[raw.len - 1] != '"') {
        return ArcStrError.InvalidFormat;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 1;
    const end = raw.len - 1;
    while (i < end) {
        const b = raw[i];
        if (b == '\\') {
            i += 1;
            if (i >= end) {
                return ArcStrError.InvalidFormat;
            }
            const esc = raw[i];
            if (esc == '"') {
                out.append(alloc, '"') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == '\\') {
                out.append(alloc, '\\') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == '/') {
                out.append(alloc, '/') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 'n') {
                out.append(alloc, '\n') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 'r') {
                out.append(alloc, '\r') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 't') {
                out.append(alloc, '\t') catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 'b') {
                out.append(alloc, 0x08) catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 'f') {
                out.append(alloc, 0x0C) catch return ArcStrError.OutOfMemory;
                i += 1;
            } else if (esc == 'u') {
                if (i + 4 >= end) {
                    return ArcStrError.InvalidFormat;
                }
                const d0 = parseHexDigit(raw[i + 1]) ?? return ArcStrError.InvalidFormat;
                const d1 = parseHexDigit(raw[i + 2]) ?? return ArcStrError.InvalidFormat;
                const d2 = parseHexDigit(raw[i + 3]) ?? return ArcStrError.InvalidFormat;
                const d3 = parseHexDigit(raw[i + 4]) ?? return ArcStrError.InvalidFormat;
                const code: u21 = (@as(u21, d0) << 12) | (@as(u21, d1) << 8) | (@as(u21, d2) << 4) | @as(u21, d3);
                let utf8_buf: [4]u8 = [0, 0, 0, 0];
                const n = std.unicode.utf8Encode(code, &utf8_buf) catch return ArcStrError.InvalidUtf8;
                out.appendSlice(alloc, utf8_buf[0..n]) catch return ArcStrError.OutOfMemory;
                i += 5;
            } else {
                return ArcStrError.InvalidFormat;
            }
        } else if (b < 0x20) {
            return ArcStrError.InvalidFormat;
        } else {
            out.append(alloc, b) catch return ArcStrError.OutOfMemory;
            i += 1;
        }
    }

    if (!isValidUtf8(out.items)) {
        return ArcStrError.InvalidUtf8;
    }
    return out.toOwnedSlice(alloc) catch return ArcStrError.OutOfMemory;
}

/// Serializes an `ArcStr` to a JSON string literal.
pub fn serializeArcStr(alloc: std.mem.Allocator, value: *const ArcStr): ArcStrError![]u8 {
    return serializeJsonSlice(alloc, value.asStr());
}

/// Deserializes a JSON string literal into an `ArcStr`.
pub fn deserializeArcStr(alloc: std.mem.Allocator, raw: []const u8): ArcStrError!ArcStr {
    const decoded = try deserializeJsonSlice(alloc, raw);
    defer { unsafe { alloc.free(decoded); } }
    return ArcStr.fromSlice(alloc, decoded);
}

/// Serializes a `Substr` to a JSON string literal.
pub fn serializeSubstr(alloc: std.mem.Allocator, value: *const Substr): ArcStrError![]u8 {
    return serializeJsonSlice(alloc, value.asStr());
}

/// Deserializes a JSON string literal into a `Substr`.
pub fn deserializeSubstr(alloc: std.mem.Allocator, raw: []const u8): ArcStrError!Substr {
    const arc = try deserializeArcStr(alloc, raw);
    return Substr.full(arc);
}
