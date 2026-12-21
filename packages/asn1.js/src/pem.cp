// asn1.js/src/pem.cp — PEMEncoder & PEMDecoder reusing cap:encoding Base64
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { toUpper, strEq } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { Asn1Error } from "./constants.cp";
import { Asn1Value, DERDecoder } from "./derDecoder.cp";
import { DEREncoder } from "./derEncoder.cp";

fn toUpperAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    * = toUpper(s, out);
    return out;
}

/// Encode DER bytes into a 64-column line-wrapped PEM block with `label` (`PEMEncoder`).
pub fn encodeDerToPem(allocator: std.mem.Allocator, der_bytes: []const u8, label: []const u8): ![]u8 {
    const b64 = Base64.encodeAlloc(allocator, der_bytes) catch return Asn1Error.InvalidBase64;
    defer { unsafe { allocator.free(b64); } }
    const upper_label = try toUpperAlloc(allocator, label);
    defer { unsafe { allocator.free(upper_label); } }

    let out = OwnedBytes.init(allocator);
    try out.appendSlice("-----BEGIN ");
    try out.appendSlice(upper_label);
    try out.appendSlice("-----\n");

    let pos: usize = 0;
    while (pos < b64.len) {
        const end = if (pos + 64 < b64.len) pos + 64 else b64.len;
        try out.appendSlice(b64[pos..end]);
        try out.appendByte('\n');
        pos = end;
    }

    try out.appendSlice("-----END ");
    try out.appendSlice(upper_label);
    try out.appendSlice("-----");
    return try out.toOwnedSlice();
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
    defer { unsafe { allocator.free(upper_label); } }

    const begin_marker = try std.fmt.allocPrint(allocator, "-----BEGIN {s}-----", .{upper_label});
    defer { unsafe { allocator.free(begin_marker); } }
    const end_marker = try std.fmt.allocPrint(allocator, "-----END {s}-----", .{upper_label});
    defer { unsafe { allocator.free(end_marker); } }

    let in_section = false;
    let found_end = false;
    let b64_clean = OwnedBytes.init(allocator);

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
                    try b64_clean.appendByte(ch);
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
        defer { unsafe { allocator.free(der); } }
        return try encodeDerToPem(allocator, der, label);
    }
}

pub struct PEMDecoder {
    pub enc: []const u8 = "pem",

    pub static fn decode(allocator: std.mem.Allocator, pem_text: []const u8, label: []const u8): !Asn1Value {
        const der = try decodePemToDer(allocator, pem_text, label);
        defer { unsafe { allocator.free(der); } }
        return try DERDecoder.decode(allocator, der);
    }
}
