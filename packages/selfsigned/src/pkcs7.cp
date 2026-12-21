// PKCS#7 (CMS SignedData) wrapper for X.509 PEM certificates (port of selfsigned/pkcs7.js)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { encodeToSlice, encodedLen, decodeToSlice, maxDecodedLen } from "cap:base64";
import { TAG_INTEGER, TAG_OID, TAG_SEQUENCE, TAG_SET } from "cap:crypto";

pub const Pkcs7Error = error{ InvalidPem, OutOfMemory };

const OID_PKCS7_DATA: [9]u8 = [ 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x07, 0x01 ];
const OID_PKCS7_SIGNED_DATA: [9]u8 = [ 0x2A, 0x86, 0x48, 0x86, 0xF7, 0x0D, 0x01, 0x07, 0x02 ];

pub fn appendDerLength(alloc: std.mem.Allocator, out: *std.ArrayList(u8), len: usize): !void {
    if (len < 128) {
        try out.append(alloc, @intCast(len));
    } else if (len <= 0xFF) {
        try out.append(alloc, 0x81);
        try out.append(alloc, @intCast(len));
    } else if (len <= 0xFFFF) {
        try out.append(alloc, 0x82);
        try out.append(alloc, @intCast((len >> 8) & 0xFF));
        try out.append(alloc, @intCast(len & 0xFF));
    } else {
        try out.append(alloc, 0x83);
        try out.append(alloc, @intCast((len >> 16) & 0xFF));
        try out.append(alloc, @intCast((len >> 8) & 0xFF));
        try out.append(alloc, @intCast(len & 0xFF));
    }
}

pub fn wrapDerTlv(alloc: std.mem.Allocator, tag: u8, content: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, tag);
    try appendDerLength(alloc, &out, content.len);
    try out.appendSlice(alloc, content);
    return out.toOwnedSlice(alloc);
}

pub fn appendDerTlv(alloc: std.mem.Allocator, out: *std.ArrayList(u8), tag: u8, content: []const u8): !void {
    try out.append(alloc, tag);
    try appendDerLength(alloc, out, content.len);
    try out.appendSlice(alloc, content);
}

pub fn encodePemBlock(alloc: std.mem.Allocator, label: []const u8, der: []const u8): ![]u8 {
    const b64_buf = try unsafe { alloc.alloc(u8, encodedLen(der.len, .Standard)) };
    defer { unsafe { alloc.free(b64_buf); } }
    const b64 = try encodeToSlice(b64_buf, der, .Standard);

    let out = OwnedBytes.init(alloc);
    try out.appendSlice("-----BEGIN ");
    try out.appendSlice(label);
    try out.appendSlice("-----\n");
    let offset: usize = 0;
    while (offset < b64.len) {
        const end = @min(offset + 64, b64.len);
        try out.appendSlice(b64[offset..end]);
        try out.appendByte('\n');
        offset = end;
    }
    try out.appendSlice("-----END ");
    try out.appendSlice(label);
    try out.appendSlice("-----\n");
    return out.toOwnedSlice();
}

pub fn decodePemBody(alloc: std.mem.Allocator, pem: []const u8): ![]u8 {
    let clean = OwnedBytes.init(alloc);
    let it = std.mem.splitScalar(u8, pem, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trim(u8, line, " \t\r");
        if (trimmed.len == 0 or std.mem.startsWith(u8, trimmed, "-----")) continue;
        try clean.appendSlice(trimmed);
    }
    if (clean.items.len == 0) return error.InvalidPem;
    const raw = try unsafe { alloc.alloc(u8, maxDecodedLen(clean.items.len)) };
    errdefer { unsafe { alloc.free(raw); } }
    const decoded = decodeToSlice(raw, clean.items, .Standard) catch return error.InvalidPem;
    if (decoded.len == raw.len) return raw;
    const exact = try unsafe { alloc.dupe(u8, decoded) };
    unsafe { alloc.free(raw); }
    return exact;
}

/// Create PKCS#7 PEM formatted certificate bundle from a PEM X.509 certificate.
pub fn createPkcs7(alloc: std.mem.Allocator, cert_pem: []const u8): ![]u8 {
    const cert_der = try decodePemBody(alloc, cert_pem);
    defer { unsafe { alloc.free(cert_der); } }

    const ver_one: [1]u8 = [ 0x01 ];
    const empty_bytes: [0]u8 = [];
    const data_oid = try wrapDerTlv(alloc, TAG_OID, &OID_PKCS7_DATA);
    defer { unsafe { alloc.free(data_oid); } }
    const encap_ci = try wrapDerTlv(alloc, TAG_SEQUENCE, data_oid);
    defer { unsafe { alloc.free(encap_ci); } }

    let sd_body = std.ArrayList(u8).empty;
    defer sd_body.deinit(alloc);
    try appendDerTlv(alloc, &sd_body, TAG_INTEGER, &ver_one);
    try appendDerTlv(alloc, &sd_body, TAG_SET, &empty_bytes);
    try sd_body.appendSlice(alloc, encap_ci);
    try appendDerTlv(alloc, &sd_body, 0xA0, cert_der);
    try appendDerTlv(alloc, &sd_body, TAG_SET, &empty_bytes);
    const signed_data = try wrapDerTlv(alloc, TAG_SEQUENCE, sd_body.items);
    defer { unsafe { alloc.free(signed_data); } }

    let ci_body = std.ArrayList(u8).empty;
    defer ci_body.deinit(alloc);
    try appendDerTlv(alloc, &ci_body, TAG_OID, &OID_PKCS7_SIGNED_DATA);
    try appendDerTlv(alloc, &ci_body, 0xA0, signed_data);
    const content_info = try wrapDerTlv(alloc, TAG_SEQUENCE, ci_body.items);
    defer { unsafe { alloc.free(content_info); } }
    return encodePemBlock(alloc, "PKCS7", content_info);
}
