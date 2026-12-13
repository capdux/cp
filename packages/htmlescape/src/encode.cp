// Pure CP port of htmlescape::encode (crates.io/htmlescape@0.3.1)
//
// Provides `encodeMinimal`, `encodeMinimalW`, `encodeAttribute`, and `encodeAttributeW`.

const std = @import("std");
import { writeChar, Chars } from "./io_support.cp";
import { lookupMinimalEntity } from "./entities.cp";

/// Returns true if `c` is an ASCII alphanumeric character (`0-9`, `A-Z`, `a-z`).
fn isAsciiAlnum(c: u21): bool {
    if (c >= 'a' and c <= 'z') return true;
    if (c >= 'A' and c <= 'Z') return true;
    if (c >= '0' and c <= '9') return true;
    return false;
}

/// Writes an uppercase hexadecimal HTML entity (`&#xHH;`) for a codepoint `< 256`.
fn writeHex(writer: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, c: u21): void! {
    const hex = "0123456789ABCDEF";
    const n: u8 = c as u8;
    let buf: [6]u8 = undefined;
    buf[0] = '&';
    buf[1] = '#';
    buf[2] = 'x';
    buf[3] = hex[((n & 0xF0) >> 4) as usize];
    buf[4] = hex[(n & 0x0F) as usize];
    buf[5] = ';';
    try writer.appendSlice(allocator, buf[0..6]);
}

/// HTML entity-encodes `s` with the minimal entity set (`"`, `&`, `'`, `<`, `>`)
/// into `writer`.
pub fn encodeMinimalW(s: []const u8, writer: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): void! {
    let it = Chars.init(s);
    while (true) {
        const next_opt = try it.next();
        if (c := next_opt) {
            if (entity := lookupMinimalEntity(c)) {
                try writer.appendSlice(allocator, entity);
            } else {
                try writeChar(writer, allocator, c);
            }
        } else {
            break;
        }
    }
}

/// HTML entity-encodes `s` with the minimal set of entities:
/// - `"` -> `&quot;`
/// - `&` -> `&amp;`
/// - `'` -> `&#x27;`
/// - `<` -> `&lt;`
/// - `>` -> `&gt;`
pub fn encodeMinimal(allocator: std.mem.Allocator, s: []const u8): []u8! {
    let writer = std.ArrayListUnmanaged(u8).empty;
    errdefer writer.deinit(allocator);
    try writer.ensureTotalCapacity(allocator, (s.len / 3 + 1) * 4);
    try encodeMinimalW(s, &writer, allocator);
    return try writer.toOwnedSlice(allocator);
}

/// HTML entity-encodes `s` for safe use inside HTML attribute values into `writer`.
/// All minimal entities are encoded plus every non-alphanumeric codepoint `< 256`
/// is encoded as `&#xHH;`.
pub fn encodeAttributeW(s: []const u8, writer: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): void! {
    let it = Chars.init(s);
    while (true) {
        const next_opt = try it.next();
        if (c := next_opt) {
            const b: u32 = c as u32;
            if (entity := lookupMinimalEntity(c)) {
                try writer.appendSlice(allocator, entity);
            } else if (b < 256 and (b > 127 or !isAsciiAlnum(c))) {
                try writeHex(writer, allocator, c);
            } else {
                try writeChar(writer, allocator, c);
            }
        } else {
            break;
        }
    }
}

/// HTML entity-encodes `s` for use in HTML attribute values, returning an owned slice.
pub fn encodeAttribute(allocator: std.mem.Allocator, s: []const u8): []u8! {
    let writer = std.ArrayListUnmanaged(u8).empty;
    errdefer writer.deinit(allocator);
    try writer.ensureTotalCapacity(allocator, s.len * 3);
    try encodeAttributeW(s, &writer, allocator);
    return try writer.toOwnedSlice(allocator);
}
