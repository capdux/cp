// devalue/src/base64.cp — Base64 ArrayBuffer codec backed by cap:base64
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";

pub const Base64Err = error{ InvalidBase64, OutOfMemory };

pub fn encode64(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 {
    return encodeAlloc(allocator, bytes, Base64Variant.Standard) catch return error.OutOfMemory;
}

pub fn decode64(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 {
    let cleaned = OwnedBytes.init(allocator);
    for (ch of base64) {
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') continue;
        try cleaned.appendByte(ch);
    }
    if (cleaned.items.len == 0) return try unsafe { allocator.alloc(u8, 0) };
    return decodeAlloc(allocator, cleaned.items, Base64Variant.Standard) catch |e| {
        if (e == error.OutOfMemory) return Base64Err.OutOfMemory;
        return Base64Err.InvalidBase64;
    };
}

pub fn encodeNative(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 { return try encode64(allocator, bytes); }
pub fn decodeNative(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 { return try decode64(allocator, base64); }
pub fn encodeBuffer(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 { return try encode64(allocator, bytes); }
pub fn decodeBuffer(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 { return try decode64(allocator, base64); }
pub fn encodeLegacy(allocator: std.mem.Allocator, bytes: []const u8) -> ![]u8 { return try encode64(allocator, bytes); }
pub fn decodeLegacy(allocator: std.mem.Allocator, base64: []const u8) -> Base64Err![]u8 { return try decode64(allocator, base64); }
