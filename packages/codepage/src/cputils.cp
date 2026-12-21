import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { lookupPart1 } from "./sbcs_part1.cp";
import { lookupPart2 } from "./sbcs_part2.cp";
import { lookupPart3 } from "./sbcs_part3.cp";
import { lookupPart4 } from "./sbcs_part4.cp";
import {
    CP_UTF8,
    CP_UTF16LE,
    CP_UTF16BE,
    CP_UTF32LE,
    CP_UTF32BE,
    CP_US_ASCII,
    CP_UTF7,
    isUtfCodepage,
    decodeUtf8,
    encodeUtf8,
    decodeUtf16,
    encodeUtf16,
    decodeUtf32,
    encodeUtf32,
    decodeUsAscii,
    encodeUsAscii,
    decodeUtf7,
    encodeUtf7,
} from "./utf.cp";
import {
    CP_SHIFT_JIS,
    CP_GBK,
    CP_EUC_KR,
    CP_BIG5,
    isDbcsCodepage,
    decodeDbcs,
    encodeDbcs,
} from "./dbcs.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const VERSION: []const u8 = "1.15.0";

pub struct EncodeOptions {
    strict: bool = false,
    replacement: u8 = '?',
}

pub struct CodepageAlias {
    name: []const u8,
    cp: u32,
}

pub const CP_ALIASES: [44]CodepageAlias = [
    CodepageAlias{ name: "utf-8", cp: 65001 },
    CodepageAlias{ name: "utf8", cp: 65001 },
    CodepageAlias{ name: "utf-16le", cp: 1200 },
    CodepageAlias{ name: "utf16le", cp: 1200 },
    CodepageAlias{ name: "ucs-2", cp: 1200 },
    CodepageAlias{ name: "utf-16be", cp: 1201 },
    CodepageAlias{ name: "utf16be", cp: 1201 },
    CodepageAlias{ name: "utf-32le", cp: 12000 },
    CodepageAlias{ name: "utf-32be", cp: 12001 },
    CodepageAlias{ name: "utf-7", cp: 65000 },
    CodepageAlias{ name: "ascii", cp: 20127 },
    CodepageAlias{ name: "us-ascii", cp: 20127 },
    CodepageAlias{ name: "cp437", cp: 437 },
    CodepageAlias{ name: "ibm437", cp: 437 },
    CodepageAlias{ name: "cp850", cp: 850 },
    CodepageAlias{ name: "ibm850", cp: 850 },
    CodepageAlias{ name: "cp852", cp: 852 },
    CodepageAlias{ name: "cp866", cp: 866 },
    CodepageAlias{ name: "cp874", cp: 874 },
    CodepageAlias{ name: "shift_jis", cp: 932 },
    CodepageAlias{ name: "sjis", cp: 932 },
    CodepageAlias{ name: "gbk", cp: 936 },
    CodepageAlias{ name: "gb2312", cp: 936 },
    CodepageAlias{ name: "euc-kr", cp: 949 },
    CodepageAlias{ name: "big5", cp: 950 },
    CodepageAlias{ name: "windows-1250", cp: 1250 },
    CodepageAlias{ name: "windows-1251", cp: 1251 },
    CodepageAlias{ name: "windows-1252", cp: 1252 },
    CodepageAlias{ name: "cp1252", cp: 1252 },
    CodepageAlias{ name: "windows-1253", cp: 1253 },
    CodepageAlias{ name: "windows-1254", cp: 1254 },
    CodepageAlias{ name: "windows-1255", cp: 1255 },
    CodepageAlias{ name: "windows-1256", cp: 1256 },
    CodepageAlias{ name: "windows-1257", cp: 1257 },
    CodepageAlias{ name: "windows-1258", cp: 1258 },
    CodepageAlias{ name: "macintosh", cp: 10000 },
    CodepageAlias{ name: "macroman", cp: 10000 },
    CodepageAlias{ name: "koi8-r", cp: 20866 },
    CodepageAlias{ name: "koi8-u", cp: 21866 },
    CodepageAlias{ name: "iso-8859-1", cp: 28591 },
    CodepageAlias{ name: "latin1", cp: 28591 },
    CodepageAlias{ name: "iso-8859-2", cp: 28592 },
    CodepageAlias{ name: "iso-8859-15", cp: 28605 },
    CodepageAlias{ name: "ebcdic-us", cp: 37 },
];

pub fn lookupSbcsTable(cp: u32): (*const [256]u16)? {
    if (t := lookupPart1(cp)) return t;
    if (t := lookupPart2(cp)) return t;
    if (t := lookupPart3(cp)) return t;
    if (t := lookupPart4(cp)) return t;
    return null;
}

/// Returns true if `cp` is supported by this library (110 SBCS + 7 UTF/ASCII + 4 DBCS = 121 codepages).
pub fn hascp(cp: u32): bool {
    if (isUtfCodepage(cp)) return true;
    if (isDbcsCodepage(cp)) return true;
    return lookupSbcsTable(cp) != null;
}

fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// Resolves an IANA/Windows/DOS encoding label (or numeric string like `"1252"`) to its numeric codepage ID.
pub fn resolveCodepageName(name: []const u8): u32? {
    for (entry of CP_ALIASES) {
        if (eqIgnoreCaseAscii(entry.name, name)) return entry.cp;
    }
    if (name.len > 0 && name[0] >= '0' && name[0] <= '9') {
        const parsed = std.fmt.parseInt(u32, name, 10) catch return null;
        if (hascp(parsed)) return parsed;
    }
    return null;
}

pub fn sbcsDecode(alloc: std.mem.Allocator, table: *const [256]u16, data: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (b of data) {
        const ucp: u32 = u32(table[b]);
        let buf: [4]u8 = [0, 0, 0, 0];
        const n = encodeCodepoint(ucp, &buf);
        if (n > 0) {
            try out.appendSlice(buf[0..n]);
        } else {
            try out.appendSlice("\xEF\xBF\xBD");
        }
    }
    return out.toOwnedSlice();
}

fn findByteInSbcs(table: *const [256]u16, cp: u32): u8? {
    if (cp > 0xFFFF) return null;
    const target: u16 = @intCast(cp);
    // Fast-path: ASCII identity check
    if (cp < 128 && table[cp] == target) {
        return @intCast(cp);
    }
    let i: usize = 0;
    while (i < 256) : (i += 1) {
        if (table[i] == target) return @intCast(i);
    }
    return null;
}

pub fn sbcsEncode(alloc: std.mem.Allocator, table: *const [256]u16, utf8_str: []const u8, opts: EncodeOptions): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        i += if (d.len > 0) d.len else 1;
        if (b := findByteInSbcs(table, d.codepoint)) {
            try out.appendByte(b);
        } else {
            if (opts.strict) return error.UnmappableCharacter;
            try out.appendByte(opts.replacement);
        }
    }
    return out.toOwnedSlice();
}

/// Decodes raw bytes encoded in codepage `cp` into a UTF-8 string (`cptable.utils.decode`).
pub fn decode(alloc: std.mem.Allocator, cp: u32, data: []const u8): ![]u8 {
    if (cp == CP_UTF8) return decodeUtf8(alloc, data);
    if (cp == CP_UTF16LE) return decodeUtf16(alloc, data, false);
    if (cp == CP_UTF16BE) return decodeUtf16(alloc, data, true);
    if (cp == CP_UTF32LE) return decodeUtf32(alloc, data, false);
    if (cp == CP_UTF32BE) return decodeUtf32(alloc, data, true);
    if (cp == CP_US_ASCII) return decodeUsAscii(alloc, data);
    if (cp == CP_UTF7) return decodeUtf7(alloc, data);
    if (isDbcsCodepage(cp)) return decodeDbcs(alloc, cp, data);
    if (table := lookupSbcsTable(cp)) {
        return sbcsDecode(alloc, table, data);
    }
    return error.UnsupportedCodepage;
}

/// Encodes a UTF-8 string into raw bytes in codepage `cp` (`cptable.utils.encode`).
pub fn encode(alloc: std.mem.Allocator, cp: u32, utf8_str: []const u8, opts: EncodeOptions): ![]u8 {
    if (cp == CP_UTF8) return encodeUtf8(alloc, utf8_str);
    if (cp == CP_UTF16LE) return encodeUtf16(alloc, utf8_str, false);
    if (cp == CP_UTF16BE) return encodeUtf16(alloc, utf8_str, true);
    if (cp == CP_UTF32LE) return encodeUtf32(alloc, utf8_str, false);
    if (cp == CP_UTF32BE) return encodeUtf32(alloc, utf8_str, true);
    if (cp == CP_US_ASCII) return encodeUsAscii(alloc, utf8_str, opts.replacement);
    if (cp == CP_UTF7) return encodeUtf7(alloc, utf8_str);
    if (isDbcsCodepage(cp)) return encodeDbcs(alloc, cp, utf8_str, opts.replacement);
    if (table := lookupSbcsTable(cp)) {
        return sbcsEncode(alloc, table, utf8_str, opts);
    }
    return error.UnsupportedCodepage;
}

/// Convenience helper: decodes using an encoding name label (e.g. `"windows-1252"`, `"cp437"`, `"utf-16le"`).
pub fn decodeByName(alloc: std.mem.Allocator, name: []const u8, data: []const u8): ![]u8 {
    const cp = resolveCodepageName(name) ?? return error.UnsupportedCodepage;
    return decode(alloc, cp, data);
}

/// Convenience helper: encodes using an encoding name label.
pub fn encodeByName(alloc: std.mem.Allocator, name: []const u8, utf8_str: []const u8, opts: EncodeOptions): ![]u8 {
    const cp = resolveCodepageName(name) ?? return error.UnsupportedCodepage;
    return encode(alloc, cp, utf8_str, opts);
}
