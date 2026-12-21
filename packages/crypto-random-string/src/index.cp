// Source: npm/crypto-random-string@6.0.0 (https://github.com/sindresorhus/crypto-random-string, MIT) | Upstream LOC: 104 -> CP LOC: 124 (119.2%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { fillRandom } from "cap:crypto";
import { Base64, Hex } from "cap:encoding";
import { utf8SeqLen } from "cap:utf8";

pub const MAX_BYTES_PER_REQUEST: usize = 65_536;
pub const MAX_CHARACTER_SET_SIZE: usize = 0x1_00_00;

pub const RandomStringError = error{
    BothTypeAndCharacters, EmptyCharacters, TooManyCharacters, UnknownType, OutOfMemory,
};

pub enum RandomStringType {
    hex, base64, url_safe, numeric, distinguishable, ascii_printable, alphanumeric,
}

pub struct Options {
    length: usize,
    type_kind: RandomStringType? = null,
    type_name: ([]const u8)? = null,
    characters: ([]const u8)? = null,
}

pub const CHARSET_URL_SAFE: []const u8 = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~";
pub const CHARSET_NUMERIC: []const u8 = "0123456789";
pub const CHARSET_DISTINGUISHABLE: []const u8 = "CDEHKMPRTUWXY012458";
pub const CHARSET_ASCII_PRINTABLE: []const u8 = "!\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~";
pub const CHARSET_ALPHANUMERIC: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

fn fillWithRandomBytes(buf: []u8) {
    let offset: usize = 0;
    while (offset < buf.len) {
        const end = @min(offset + MAX_BYTES_PER_REQUEST, buf.len);
        fillRandom(buf[offset..end]);
        offset = end;
    }
}

pub fn parseTypeName(name: []const u8): RandomStringType? {
    if (std.mem.eql(u8, name, "hex")) return .hex;
    if (std.mem.eql(u8, name, "base64")) return .base64;
    if (std.mem.eql(u8, name, "url-safe")) return .url_safe;
    if (std.mem.eql(u8, name, "numeric")) return .numeric;
    if (std.mem.eql(u8, name, "distinguishable")) return .distinguishable;
    if (std.mem.eql(u8, name, "ascii-printable")) return .ascii_printable;
    if (std.mem.eql(u8, name, "alphanumeric")) return .alphanumeric;
    return null;
}

fn generateForCustomCharacters(alloc: std.mem.Allocator, length: usize, raw_chars: []const u8): []u8! {
    let slices = ManagedVec<[]const u8>.init(alloc);
    let pos: usize = 0;
    while (pos < raw_chars.len) {
        const step = @min(utf8SeqLen(raw_chars[pos]), raw_chars.len - pos);
        const n = if (step == 0) @as(usize, 1) else step;
        try slices.push(raw_chars[pos..pos + n]);
        pos += n;
    }
    const char_count = slices.items.len;
    if (char_count == 0) return RandomStringError.EmptyCharacters;
    if (char_count > MAX_CHARACTER_SET_SIZE) return RandomStringError.TooManyCharacters;
    if (length == 0) return try unsafe { alloc.alloc(u8, 0) };

    const valid_selector_count = (MAX_CHARACTER_SET_SIZE / char_count) * char_count;
    const est_f = 1.1 * @as(f64, @floatFromInt(length)) * (@as(f64, @floatFromInt(MAX_CHARACTER_SET_SIZE)) / @as(f64, @floatFromInt(valid_selector_count)));
    const entropy_len: usize = @max(@as(usize, 1), @as(usize, @intFromFloat(@ceil(est_f))));
    const entropy_bytes = try unsafe { alloc.alloc(u8, entropy_len * 2) };
    defer { unsafe { alloc.free(entropy_bytes); } }

    let out = OwnedBytes.init(alloc);
    let produced: usize = 0;
    while (produced < length) {
        fillWithRandomBytes(entropy_bytes);
        for (i of 0..entropy_len) {
            const val: usize = @as(usize, std.mem.readInt(u16, entropy_bytes[i * 2 ..][0..2], .little));
            if (val < valid_selector_count) {
                try out.appendSlice(slices.items[val % char_count]);
                produced += 1;
                if (produced == length) return try out.toOwnedSlice();
            }
        }
    }
    return try out.toOwnedSlice();
}

pub fn cryptoRandomString(alloc: std.mem.Allocator, opts: Options): []u8! {
    if ((opts.type_kind != null or opts.type_name != null) and opts.characters != null) {
        return RandomStringError.BothTypeAndCharacters;
    }
    if (chars := opts.characters) return generateForCustomCharacters(alloc, opts.length, chars);

    let kind: RandomStringType = .hex;
    if (k := opts.type_kind) { kind = k; } else if (tn := opts.type_name) {
        kind = parseTypeName(tn) orelse return RandomStringError.UnknownType;
    }
    if (opts.length == 0) return try unsafe { alloc.alloc(u8, 0) };

    switch (kind) {
        .url_safe => return generateForCustomCharacters(alloc, opts.length, CHARSET_URL_SAFE),
        .numeric => return generateForCustomCharacters(alloc, opts.length, CHARSET_NUMERIC),
        .distinguishable => return generateForCustomCharacters(alloc, opts.length, CHARSET_DISTINGUISHABLE),
        .ascii_printable => return generateForCustomCharacters(alloc, opts.length, CHARSET_ASCII_PRINTABLE),
        .alphanumeric => return generateForCustomCharacters(alloc, opts.length, CHARSET_ALPHANUMERIC),
        .base64 => {
            const raw = try unsafe { alloc.alloc(u8, (opts.length * 3 + 3) / 4) };
            defer { unsafe { alloc.free(raw); } }
            fillWithRandomBytes(raw);
            const enc = try Base64.encodeAlloc(alloc, raw);
            defer { unsafe { alloc.free(enc); } }
            return try unsafe { alloc.dupe(u8, enc[0..opts.length]) };
        },
        .hex => {
            const raw = try unsafe { alloc.alloc(u8, (opts.length + 1) / 2) };
            defer { unsafe { alloc.free(raw); } }
            fillWithRandomBytes(raw);
            const enc = try Hex.encodeAlloc(alloc, raw);
            defer { unsafe { alloc.free(enc); } }
            return try unsafe { alloc.dupe(u8, enc[0..opts.length]) };
        },
    }
}
