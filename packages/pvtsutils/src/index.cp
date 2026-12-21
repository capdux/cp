// Source: npm/pvtsutils@1.3.6 (https://github.com/PeculiarVentures/pvtsutils, MIT) | Upstream LOC: 393 -> CP LOC: 385 (98.0%)
// Typed-array / BufferSource / hex / base64 / base64url / UTF-8 / UTF-16 converter utilities.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { bytesEq, readU16BE, readU16LE, writeU16BE, writeU16LE } from "cap:bin";
import { isHexDigit, isSpace, hexVal, hexCharLower, eqIgnoreCase } from "cap:ascii";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";

pub const PvtsError = error{
    UnknownEncoding,
    InvalidBase64,
    InvalidBase64Url,
    InvalidHex,
    InvalidUtf8,
    OutOfMemory,
};

pub struct BufferSource {
    data: []const u8,
    byte_offset: usize = 0,
    byte_length: usize = 0,
    is_view: bool = false,

    pub static fn fromBuffer(buf: []const u8): BufferSource {
        return BufferSource {
            data: buf,
            byte_offset: 0,
            byte_length: buf.len,
            is_view: false,
        };
    }

    pub static fn fromView(buf: []const u8, offset: usize, length: usize): BufferSource {
        const clamped_off = @min(offset, buf.len);
        const clamped_len = @min(length, buf.len - clamped_off);
        return BufferSource {
            data: buf,
            byte_offset: clamped_off,
            byte_length: clamped_len,
            is_view: true,
        };
    }
}

pub struct BufferSourceConverter {
    pub static fn isArrayBuffer(src: BufferSource): bool {
        return !src.is_view;
    }

    pub static fn isArrayBufferView(src: BufferSource): bool {
        return src.is_view;
    }

    pub static fn isBufferSource(src: BufferSource): bool {
        return src.is_view || !src.is_view;
    }

    pub static fn toUint8Array(src: BufferSource): []const u8 {
        const end = @min(src.byte_offset + src.byte_length, src.data.len);
        return src.data[src.byte_offset..end];
    }

    pub static fn toArrayBuffer(alloc: std.mem.Allocator, src: BufferSource): ![]u8 {
        return try unsafe { alloc.dupe(u8, BufferSourceConverter.toUint8Array(src)) };
    }

    pub static fn isEqual(a: BufferSource, b: BufferSource): bool {
        return bytesEq(BufferSourceConverter.toUint8Array(a), BufferSourceConverter.toUint8Array(b));
    }

    pub static fn concat(alloc: std.mem.Allocator, buffers: []const BufferSource): ![]u8 {
        let total: usize = 0;
        for (i of 0..buffers.len) {
            total += BufferSourceConverter.toUint8Array(buffers[i]).len;
        }
        let out = try unsafe { alloc.alloc(u8, total) };
        let pos: usize = 0;
        for (i of 0..buffers.len) {
            const view = BufferSourceConverter.toUint8Array(buffers[i]);
            @memcpy(out[pos .. pos + view.len], view);
            pos += view.len;
        }
        return out;
    }
}

pub struct Utf8Converter {
    pub static fn fromString(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        return try unsafe { alloc.dupe(u8, text) };
    }

    pub static fn toString(alloc: std.mem.Allocator, buffer: []const u8): ![]u8 {
        if (!isValidUtf8(buffer)) return PvtsError.InvalidUtf8;
        return try unsafe { alloc.dupe(u8, buffer) };
    }
}

pub struct Utf16Converter {
    pub static fn toString(alloc: std.mem.Allocator, buffer: []const u8, little_endian: bool): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        let tmp: [4]u8 = [0, 0, 0, 0];
        while (i + 2 <= buffer.len) {
            const unit = if (little_endian)
                (readU16LE(buffer, i) ?? 0)
            else
                (readU16BE(buffer, i) ?? 0);
            i += 2;
            let cp: u32 = unit as u32;
            if (unit >= 0xD800 && unit <= 0xDBFF && i + 2 <= buffer.len) {
                const low = if (little_endian)
                    (readU16LE(buffer, i) ?? 0)
                else
                    (readU16BE(buffer, i) ?? 0);
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    i += 2;
                    cp = 0x10000 + (((unit as u32) - 0xD800) << 10) + ((low as u32) - 0xDC00);
                }
            }
            const n = encodeCodepoint(cp, &tmp);
            if (n > 0) {
                try out.appendSlice(tmp[0..n]);
            }
        }
        return try out.toOwnedSlice();
    }

    pub static fn fromString(alloc: std.mem.Allocator, text: []const u8, little_endian: bool): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let off: usize = 0;
        let pair: [2]u8 = [0, 0];
        while (off < text.len) {
            const d = decodeCodepoint(text, off);
            if (d.len == 0) break;
            off += d.len;
            if (d.codepoint <= 0xFFFF) {
                const u: u16 = d.codepoint as u16;
                if (little_endian) { * = writeU16LE(&pair, 0, u); }
                else { * = writeU16BE(&pair, 0, u); }
                try out.appendSlice(&pair);
            } else {
                const v = d.codepoint - 0x10000;
                const hi: u16 = (0xD800 + (v >> 10)) as u16;
                const lo: u16 = (0xDC00 + (v & 0x3FF)) as u16;
                if (little_endian) { * = writeU16LE(&pair, 0, hi); }
                else { * = writeU16BE(&pair, 0, hi); }
                try out.appendSlice(&pair);
                if (little_endian) { * = writeU16LE(&pair, 0, lo); }
                else { * = writeU16BE(&pair, 0, lo); }
                try out.appendSlice(&pair);
            }
        }
        return try out.toOwnedSlice();
    }
}

pub struct Convert {
    pub static fn isHex(data: []const u8): bool {
        if (data.len == 0) return false;
        for (i of 0..data.len) {
            const c = data[i];
            if (!(isHexDigit(c) || isSpace(c))) return false;
        }
        return true;
    }

    pub static fn isBase64(data: []const u8): bool {
        if (data.len % 4 != 0) return false;
        if (data.len == 0) return true;
        let pad_count: usize = 0;
        for (i of 0..data.len) {
            const c = data[i];
            if (c == '=') {
                pad_count += 1;
                if (pad_count > 2) return false;
            } else {
                if (pad_count > 0) return false;
                const ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '/';
                if (!ok) return false;
            }
        }
        return true;
    }

    pub static fn isBase64Url(data: []const u8): bool {
        if (data.len == 0) return false;
        for (i of 0..data.len) {
            const c = data[i];
            const ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!ok) return false;
        }
        return true;
    }

    pub static fn formatString(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (i of 0..data.len) {
            const c = data[i];
            if (c != '\n' && c != '\r' && c != '\t' && c != ' ') {
                try out.appendByte(c);
            }
        }
        return try out.toOwnedSlice();
    }

    pub static fn Base64Padding(alloc: std.mem.Allocator, base64: []const u8): ![]u8 {
        const rem = base64.len % 4;
        if (rem == 0) return try unsafe { alloc.dupe(u8, base64) };
        const pad_count = 4 - rem;
        let out = try unsafe { alloc.alloc(u8, base64.len + pad_count) };
        @memcpy(out[0..base64.len], base64);
        @memset(out[base64.len..], '=');
        return out;
    }

    pub static fn ToBase64(alloc: std.mem.Allocator, buffer: []const u8): ![]u8 {
        return try encodeAlloc(alloc, buffer, .Standard);
    }

    pub static fn FromBase64(alloc: std.mem.Allocator, base64: []const u8): ![]u8 {
        const formatted = try Convert.formatString(alloc, base64);
        defer { unsafe { alloc.free(formatted); } }
        if (formatted.len == 0) return try unsafe { alloc.alloc(u8, 0) };
        if (!Convert.isBase64(formatted)) return PvtsError.InvalidBase64;
        return decodeAlloc(alloc, formatted, .Standard) catch return PvtsError.InvalidBase64;
    }

    pub static fn ToBase64Url(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
        return try encodeAlloc(alloc, data, .UrlSafeNoPad);
    }

    pub static fn FromBase64Url(alloc: std.mem.Allocator, base64url: []const u8): ![]u8 {
        const formatted = try Convert.formatString(alloc, base64url);
        defer { unsafe { alloc.free(formatted); } }
        if (formatted.len == 0) return try unsafe { alloc.alloc(u8, 0) };
        if (!Convert.isBase64Url(formatted)) return PvtsError.InvalidBase64Url;
        return decodeAlloc(alloc, formatted, .UrlSafeNoPad) catch return PvtsError.InvalidBase64Url;
    }

    pub static fn ToHex(alloc: std.mem.Allocator, buffer: []const u8): ![]u8 {
        let out = try unsafe { alloc.alloc(u8, buffer.len * 2) };
        for (i of 0..buffer.len) {
            const b = buffer[i];
            out[i * 2] = hexCharLower(b >> 4);
            out[i * 2 + 1] = hexCharLower(b & 0x0F);
        }
        return out;
    }

    pub static fn FromHex(alloc: std.mem.Allocator, hex_str: []const u8): ![]u8 {
        const formatted = try Convert.formatString(alloc, hex_str);
        defer { unsafe { alloc.free(formatted); } }
        if (formatted.len == 0) return try unsafe { alloc.alloc(u8, 0) };
        if (!Convert.isHex(formatted)) return PvtsError.InvalidHex;
        const odd = (formatted.len % 2) != 0;
        const out_len = (formatted.len + 1) / 2;
        let out = try unsafe { alloc.alloc(u8, out_len) };
        let src_i: usize = 0;
        let dst_i: usize = 0;
        if (odd) {
            out[0] = hexVal(formatted[0]) ?? return PvtsError.InvalidHex;
            src_i = 1;
            dst_i = 1;
        }
        while (src_i + 1 < formatted.len) {
            const hi = hexVal(formatted[src_i]) ?? return PvtsError.InvalidHex;
            const lo = hexVal(formatted[src_i + 1]) ?? return PvtsError.InvalidHex;
            out[dst_i] = (hi << 4) | lo;
            src_i += 2;
            dst_i += 1;
        }
        return out;
    }

    pub static fn FromBinary(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        return try unsafe { alloc.dupe(u8, text) };
    }

    pub static fn ToBinary(alloc: std.mem.Allocator, buffer: []const u8): ![]u8 {
        return try unsafe { alloc.dupe(u8, buffer) };
    }

    pub static fn FromUtf8String(alloc: std.mem.Allocator, text: []const u8, encoding: []const u8): ![]u8 {
        if (eqIgnoreCase(encoding, "ascii")) return try Convert.FromBinary(alloc, text);
        if (eqIgnoreCase(encoding, "utf8")) return try Utf8Converter.fromString(alloc, text);
        if (eqIgnoreCase(encoding, "utf16") || eqIgnoreCase(encoding, "utf16be")) {
            return try Utf16Converter.fromString(alloc, text, false);
        }
        if (eqIgnoreCase(encoding, "utf16le") || eqIgnoreCase(encoding, "usc2") || eqIgnoreCase(encoding, "ucs2")) {
            return try Utf16Converter.fromString(alloc, text, true);
        }
        return PvtsError.UnknownEncoding;
    }

    pub static fn ToUtf8String(alloc: std.mem.Allocator, buffer: []const u8, encoding: []const u8): ![]u8 {
        if (eqIgnoreCase(encoding, "ascii")) return try Convert.ToBinary(alloc, buffer);
        if (eqIgnoreCase(encoding, "utf8")) return try Utf8Converter.toString(alloc, buffer);
        if (eqIgnoreCase(encoding, "utf16") || eqIgnoreCase(encoding, "utf16be")) {
            return try Utf16Converter.toString(alloc, buffer, false);
        }
        if (eqIgnoreCase(encoding, "utf16le") || eqIgnoreCase(encoding, "usc2") || eqIgnoreCase(encoding, "ucs2")) {
            return try Utf16Converter.toString(alloc, buffer, true);
        }
        return PvtsError.UnknownEncoding;
    }

    pub static fn ToUtf16String(alloc: std.mem.Allocator, buffer: []const u8, little_endian: bool): ![]u8 {
        return try Utf16Converter.toString(alloc, buffer, little_endian);
    }

    pub static fn FromUtf16String(alloc: std.mem.Allocator, text: []const u8, little_endian: bool): ![]u8 {
        return try Utf16Converter.fromString(alloc, text, little_endian);
    }

    pub static fn ToString(alloc: std.mem.Allocator, buffer: []const u8, enc: []const u8): ![]u8 {
        if (eqIgnoreCase(enc, "utf8")) return try Convert.ToUtf8String(alloc, buffer, "utf8");
        if (eqIgnoreCase(enc, "binary")) return try Convert.ToBinary(alloc, buffer);
        if (eqIgnoreCase(enc, "hex")) return try Convert.ToHex(alloc, buffer);
        if (eqIgnoreCase(enc, "base64")) return try Convert.ToBase64(alloc, buffer);
        if (eqIgnoreCase(enc, "base64url")) return try Convert.ToBase64Url(alloc, buffer);
        if (eqIgnoreCase(enc, "utf16le")) return try Utf16Converter.toString(alloc, buffer, true);
        if (eqIgnoreCase(enc, "utf16") || eqIgnoreCase(enc, "utf16be")) {
            return try Utf16Converter.toString(alloc, buffer, false);
        }
        return PvtsError.UnknownEncoding;
    }

    pub static fn FromString(alloc: std.mem.Allocator, str: []const u8, enc: []const u8): ![]u8 {
        if (str.len == 0) return try unsafe { alloc.alloc(u8, 0) };
        if (eqIgnoreCase(enc, "utf8")) return try Convert.FromUtf8String(alloc, str, "utf8");
        if (eqIgnoreCase(enc, "binary")) return try Convert.FromBinary(alloc, str);
        if (eqIgnoreCase(enc, "hex")) return try Convert.FromHex(alloc, str);
        if (eqIgnoreCase(enc, "base64")) return try Convert.FromBase64(alloc, str);
        if (eqIgnoreCase(enc, "base64url")) return try Convert.FromBase64Url(alloc, str);
        if (eqIgnoreCase(enc, "utf16le")) return try Utf16Converter.fromString(alloc, str, true);
        if (eqIgnoreCase(enc, "utf16") || eqIgnoreCase(enc, "utf16be")) {
            return try Utf16Converter.fromString(alloc, str, false);
        }
        return PvtsError.UnknownEncoding;
    }
}

pub struct PropEntry {
    key: []const u8,
    value: []const u8,
}

pub fn assign(alloc: std.mem.Allocator, target: *std.ArrayList(PropEntry), sources: []const []const PropEntry): !void {
    for (s of 0..sources.len) {
        const src = sources[s];
        for (i of 0..src.len) {
            let replaced = false;
            for (j of 0..target.items.len) {
                if (bytesEq(target.items[j].key, src[i].key)) {
                    target.items[j].value = src[i].value;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                try target.append(alloc, src[i]);
            }
        }
    }
}

pub fn combine(alloc: std.mem.Allocator, buffers: []const []const u8): ![]u8 {
    let total: usize = 0;
    for (i of 0..buffers.len) total += buffers[i].len;
    let out = try unsafe { alloc.alloc(u8, total) };
    let pos: usize = 0;
    for (i of 0..buffers.len) {
        @memcpy(out[pos .. pos + buffers[i].len], buffers[i]);
        pos += buffers[i].len;
    }
    return out;
}

pub fn isEqual(bytes1: []const u8, bytes2: []const u8): bool {
    return bytesEq(bytes1, bytes2);
}
