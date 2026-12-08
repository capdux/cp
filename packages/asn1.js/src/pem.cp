// asn1.js/src/pem.cp — PEMEncoder & PEMDecoder reusing cap:encoding Base64
const std = @import("std");
import { toUpper, strEq } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { Asn1Error } from "./constants.cp";
import { Asn1Value, DERDecoder } from "./derDecoder.cp";
import { DEREncoder } from "./derEncoder.cp";

fn toUpperAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try allocator.alloc(u8, s.len);
    * = toUpper(s, out);
    return out;
}

/// Encode DER bytes into a 64-column line-wrapped PEM block with `label` (`PEMEncoder`).
pub fn encodeDerToPem(allocator: std.mem.Allocator, der_bytes: []const u8, label: []const u8): ![]u8 {
    const b64 = Base64.encodeAlloc(allocator, der_bytes) catch return Asn1Error.InvalidBase64;
    defer allocator.free(b64);
    const upper_label = try toUpperAlloc(allocator, label);
    defer allocator.free(upper_label);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "-----BEGIN ");
    try out.appendSlice(allocator, upper_label);
    try out.appendSlice(allocator, "-----\n");

    let pos: usize = 0;
    while (pos < b64.len) {
        const end = if (pos + 64 < b64.len) pos + 64 else b64.len;
        try out.appendSlice(allocator, b64[pos..end]);
        try out.append(allocator, '\n');
        pos = end;
    }

    try out.appendSlice(allocator, "-----END ");
    try out.appendSlice(allocator, upper_label);
    try out.appendSlice(allocator, "-----");
    return try out.toOwnedSlice(allocator);
}

fn isBase64Char(ch: u8): bool {
    if (ch >= 'A' && ch <= 'Z') { return true; }
    if (ch >= 'a' && ch <= 'z') { return true; }
    if (ch >= '0' && ch <= '9') { return true; }
    return ch == '+' || ch == '/' || ch == '=';
}

/// Decode a PEM block matching `label` back into raw DER bytes (`PEMDecoder`).
pub fn decodePemToDer(allocator: std.mem.Allocator, pem_text: []const u8, label: []const u8): ![]u8 {
    const upper_label = try toUpperAlloc(allocator, label);
    defer allocator.free(upper_label);

    const begin_marker = try std.fmt.allocPrint(allocator, "-----BEGIN {s}-----", .{upper_label});
    defer allocator.free(begin_marker);
    const end_marker = try std.fmt.allocPrint(allocator, "-----END {s}-----", .{upper_label});
    defer allocator.free(end_marker);

    let in_section = false;
    let found_end = false;
    let b64_clean = std.ArrayList(u8).empty;
    defer b64_clean.deinit(allocator);

    let start: usize = 0;
    while (start <= pem_text.len) {
        const nl = std.mem.indexOfScalarPos(u8, pem_text, start, '\n') ?? pem_text.len;
        const raw_line = pem_text[start..nl];
        const line = std.mem.trim(u8, raw_line, " \t\r");

        if (!in_section) {
            if (strEq(line, begin_marker)) {
                in_section = true;
            }
        } else {
            if (strEq(line, end_marker)) {
                found_end = true;
                break;
            }
            for (ch of line) {
                if (isBase64Char(ch)) {
                    try b64_clean.append(allocator, ch);
                }
            }
        }
        if (nl >= pem_text.len) { break; }
        start = nl + 1;
    }

    if (!in_section || !found_end) {
        return Asn1Error.PemSectionNotFound;
    }
    return Base64.decodeAlloc(allocator, b64_clean.items) catch return Asn1Error.InvalidBase64;
}

pub struct PEMEncoder {
    pub enc: []const u8 = "pem",

    pub static fn encode(allocator: std.mem.Allocator, val: *const Asn1Value, label: []const u8): ![]u8 {
        const der = try DEREncoder.encode(allocator, val);
        defer allocator.free(der);
        return try encodeDerToPem(allocator, der, label);
    }
}

pub struct PEMDecoder {
    pub enc: []const u8 = "pem",

    pub static fn decode(allocator: std.mem.Allocator, pem_text: []const u8, label: []const u8): !Asn1Value {
        const der = try decodePemToDer(allocator, pem_text, label);
        defer allocator.free(der);
        return try DERDecoder.decode(allocator, der);
    }
}
