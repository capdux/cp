// Source: npm/crypt@0.0.2 (https://github.com/pvorb/node-crypt, BSD-3-Clause) | Upstream LOC: 96 -> CP LOC: 96 (100.0%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { Hex } from "cap:encoding";
import { fillRandom } from "cap:crypto";

/// Bit-wise rotation left of a 32-bit unsigned integer.
pub fn rotl(n: u32, b: u5): u32 {
    return std.math.rotl(u32, n, b);
}

/// Bit-wise rotation right of a 32-bit unsigned integer.
pub fn rotr(n: u32, b: u5): u32 {
    return std.math.rotr(u32, n, b);
}

/// Swap big-endian to little-endian and vice versa for a single 32-bit word.
pub fn endian(n: u32): u32 {
    return (rotl(n, 8) & 0x00FF00FF) | (rotl(n, 24) & 0xFF00FF00);
}

/// Swap endianness of every 32-bit word in-place.
pub fn endianWords(words: []u32) {
    for (i of 0..words.len) {
        words[i] = endian(words[i]);
    }
}

/// Generate a newly allocated slice of `n` cryptographically random bytes.
pub fn randomBytes(allocator: std.mem.Allocator, n: usize): []u8! {
    let out = unsafe { allocator.alloc(u8, n) }?;
    fillRandom(out);
    return out;
}

/// Convert a byte array to big-endian 32-bit words.
pub fn bytesToWords(allocator: std.mem.Allocator, bytes: []const u8): []u32! {
    const word_count = (bytes.len + 3) / 4;
    let words = unsafe { allocator.alloc(u32, word_count) }?;
    for (i of 0..word_count) {
        words[i] = 0;
    }
    let b: usize = 0;
    for (i of 0..bytes.len) {
        const shift: u5 = (24 - (b % 32)) as u5;
        words[b >> 5] |= (bytes[i] as u32) << shift;
        b += 8;
    }
    return words;
}

/// Convert big-endian 32-bit words to a byte array.
pub fn wordsToBytes(allocator: std.mem.Allocator, words: []const u32): []u8! {
    const byte_count = words.len * 4;
    let bytes = unsafe { allocator.alloc(u8, byte_count) }?;
    let b: usize = 0;
    for (i of 0..byte_count) {
        const shift: u5 = (24 - (b % 32)) as u5;
        bytes[i] = ((words[b >> 5] >> shift) & 0xFF) as u8;
        b += 8;
    }
    return bytes;
}

/// Convert a byte array to a lowercase hexadecimal string (reuses `cap:encoding` Hex).
pub fn bytesToHex(allocator: std.mem.Allocator, bytes: []const u8): []u8! {
    return Hex.encodeAlloc(allocator, bytes);
}

/// Convert a hexadecimal string to a byte array (reuses `cap:encoding` Hex).
pub fn hexToBytes(allocator: std.mem.Allocator, hex: []const u8): []u8! {
    return Hex.decodeAlloc(allocator, hex);
}

/// Convert a byte array to a standard Base64 string (reuses `cap:base64`).
pub fn bytesToBase64(allocator: std.mem.Allocator, bytes: []const u8): []u8! {
    return encodeAlloc(allocator, bytes, Base64Variant.Standard);
}

/// Convert a Base64 string to a byte array, stripping non-Base64 characters (reuses `cap:base64`).
pub fn base64ToBytes(allocator: std.mem.Allocator, b64: []const u8): []u8! {
    let cleaned = OwnedBytes.init(allocator);
    for (i of 0..b64.len) {
        const c = b64[i];
        const is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const is_digit = c >= '0' && c <= '9';
        if (is_alpha || is_digit || c == '+' || c == '/') {
            cleaned.appendByte(c)?;
        }
    }
    if (cleaned.items.len == 0) {
        return unsafe { allocator.alloc(u8, 0) };
    }
    return decodeAlloc(allocator, cleaned.items, Base64Variant.StandardNoPad);
}
