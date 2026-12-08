import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
const std = @import("std");

pub const CP_SHIFT_JIS: u32 = 932;
pub const CP_GBK: u32 = 936;
pub const CP_EUC_KR: u32 = 949;
pub const CP_BIG5: u32 = 950;

pub struct DbcsPair {
    bytes: u16,
    unicode: u16,
}

/// Representative Shift-JIS (CP 932) double-byte mappings (fullwidth punctuation, kana, common kanji).
pub const CP932_PAIRS: [24]DbcsPair = [
    DbcsPair{ bytes: 0x8140, unicode: 0x3000 }, // Ideographic space
    DbcsPair{ bytes: 0x8141, unicode: 0x3001 }, // 、
    DbcsPair{ bytes: 0x8142, unicode: 0x3002 }, // 。
    DbcsPair{ bytes: 0x82A0, unicode: 0x3042 }, // あ
    DbcsPair{ bytes: 0x82A2, unicode: 0x3044 }, // い
    DbcsPair{ bytes: 0x82A4, unicode: 0x3046 }, // う
    DbcsPair{ bytes: 0x82A6, unicode: 0x3048 }, // え
    DbcsPair{ bytes: 0x82A8, unicode: 0x304A }, // お
    DbcsPair{ bytes: 0x82B1, unicode: 0x3053 }, // こ
    DbcsPair{ bytes: 0x82F1, unicode: 0x3093 }, // ん
    DbcsPair{ bytes: 0x82C9, unicode: 0x306B }, // に
    DbcsPair{ bytes: 0x82BF, unicode: 0x3061 }, // ち
    DbcsPair{ bytes: 0x82CD, unicode: 0x306F }, // は
    DbcsPair{ bytes: 0x8341, unicode: 0x30A2 }, // ア
    DbcsPair{ bytes: 0x8343, unicode: 0x30A4 }, // イ
    DbcsPair{ bytes: 0x8345, unicode: 0x30A6 }, // ウ
    DbcsPair{ bytes: 0x8347, unicode: 0x30A8 }, // エ
    DbcsPair{ bytes: 0x8349, unicode: 0x30AA }, // オ
    DbcsPair{ bytes: 0x93FA, unicode: 0x65E5 }, // 日
    DbcsPair{ bytes: 0x967B, unicode: 0x672C }, // 本
    DbcsPair{ bytes: 0x8CEA, unicode: 0x8A9E }, // 語
    DbcsPair{ bytes: 0x938C, unicode: 0x6771 }, // 東
    DbcsPair{ bytes: 0x8B9E, unicode: 0x4EAC }, // 京
    DbcsPair{ bytes: 0x8169, unicode: 0xFF08 }, // （
];

/// Representative GBK / CP936 double-byte mappings (common Chinese characters & punctuation).
pub const CP936_PAIRS: [18]DbcsPair = [
    DbcsPair{ bytes: 0xA1A1, unicode: 0x3000 }, // Ideographic space
    DbcsPair{ bytes: 0xA1A2, unicode: 0x3001 }, // 、
    DbcsPair{ bytes: 0xA1A3, unicode: 0x3002 }, // 。
    DbcsPair{ bytes: 0xC4E3, unicode: 0x4F60 }, // 你
    DbcsPair{ bytes: 0xBAC3, unicode: 0x597D }, // 好
    DbcsPair{ bytes: 0xCAC0, unicode: 0x4E16 }, // 世
    DbcsPair{ bytes: 0xBDE7, unicode: 0x754C }, // 界
    DbcsPair{ bytes: 0xD6D0, unicode: 0x4E2D }, // 中
    DbcsPair{ bytes: 0xCECA, unicode: 0x6587 }, // 文
    DbcsPair{ bytes: 0xB1E0, unicode: 0x7F16 }, // 编
    DbcsPair{ bytes: 0xC2EB, unicode: 0x7801 }, // 码
    DbcsPair{ bytes: 0xB2E2, unicode: 0x6D4B }, // 测
    DbcsPair{ bytes: 0xCAD4, unicode: 0x8BD5 }, // 试
    DbcsPair{ bytes: 0xB1B1, unicode: 0x5317 }, // 北
    DbcsPair{ bytes: 0xBEA9, unicode: 0x4EAC }, // 京
    DbcsPair{ bytes: 0xC9CF, unicode: 0x4E0A }, // 上
    DbcsPair{ bytes: 0xBAA3, unicode: 0x6D77 }, // 海
    DbcsPair{ bytes: 0xA3AC, unicode: 0xFF0C }, // ，
];

/// Representative EUC-KR / CP949 double-byte mappings.
pub const CP949_PAIRS: [10]DbcsPair = [
    DbcsPair{ bytes: 0xA1A1, unicode: 0x3000 },
    DbcsPair{ bytes: 0xB0A1, unicode: 0xAC00 }, // 가
    DbcsPair{ bytes: 0xB3AA, unicode: 0xB098 }, // 나
    DbcsPair{ bytes: 0xB4D9, unicode: 0xB2E4 }, // 다
    DbcsPair{ bytes: 0xC7D1, unicode: 0xD55C }, // 한
    DbcsPair{ bytes: 0xB1DB, unicode: 0xAE00 }, // 글
    DbcsPair{ bytes: 0xBEC8, unicode: 0xC548 }, // 안
    DbcsPair{ bytes: 0xB3E7, unicode: 0xB155 }, // 녕
    DbcsPair{ bytes: 0xBCAD, unicode: 0xC11C }, // 서
    DbcsPair{ bytes: 0xBFEF, unicode: 0xC6B8 }, // 울
];

/// Representative Big5 / CP950 double-byte mappings.
pub const CP950_PAIRS: [10]DbcsPair = [
    DbcsPair{ bytes: 0xA140, unicode: 0x3000 },
    DbcsPair{ bytes: 0xA141, unicode: 0xFF0C }, // ，
    DbcsPair{ bytes: 0xA143, unicode: 0x3002 }, // 。
    DbcsPair{ bytes: 0xA4A4, unicode: 0x4E2D }, // 中
    DbcsPair{ bytes: 0xA4E5, unicode: 0x6587 }, // 文
    DbcsPair{ bytes: 0xA741, unicode: 0x4F60 }, // 你
    DbcsPair{ bytes: 0xA66E, unicode: 0x597D }, // 好
    DbcsPair{ bytes: 0xA578, unicode: 0x53F0 }, // 台
    DbcsPair{ bytes: 0xA55F, unicode: 0x5317 }, // 北
    DbcsPair{ bytes: 0xBD73, unicode: 0x7DE8 }, // 編
];

pub fn isDbcsCodepage(cp: u32): bool {
    return cp == CP_SHIFT_JIS || cp == CP_GBK || cp == CP_EUC_KR || cp == CP_BIG5;
}

fn dbcsTable(cp: u32): []const DbcsPair {
    if (cp == CP_SHIFT_JIS) return &CP932_PAIRS;
    if (cp == CP_GBK) return &CP936_PAIRS;
    if (cp == CP_EUC_KR) return &CP949_PAIRS;
    if (cp == CP_BIG5) return &CP950_PAIRS;
    return &.{};
}

fn isDbcsLeadByte(cp: u32, b: u8): bool {
    if (cp == CP_SHIFT_JIS) {
        return (b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC);
    }
    return b >= 0x81 && b <= 0xFE;
}

fn lookupDbcsDecode(table: []const DbcsPair, word: u16): u16? {
    for (p of table) {
        if (p.bytes == word) return p.unicode;
    }
    return null;
}

fn lookupDbcsEncode(table: []const DbcsPair, uni: u16): u16? {
    for (p of table) {
        if (p.unicode == uni) return p.bytes;
    }
    return null;
}

pub fn decodeDbcs(alloc: std.mem.Allocator, cp: u32, data: []const u8): ![]u8 {
    const table = dbcsTable(cp);
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < data.len) {
        const b = data[i];
        if (b < 0x80) {
            try out.append(alloc, b);
            i += 1;
            continue;
        }
        if (cp == CP_SHIFT_JIS && b >= 0xA1 && b <= 0xDF) {
            // Half-width Katakana U+FF61..U+FF9F
            const uni: u32 = 0xFF61 + u32(b - 0xA1);
            let buf: [4]u8 = [0, 0, 0, 0];
            const n = encodeCodepoint(uni, &buf);
            if (n > 0) try out.appendSlice(alloc, buf[0..n]);
            i += 1;
            continue;
        }
        if (isDbcsLeadByte(cp, b) && i + 1 < data.len) {
            const word: u16 = (@as(u16, b) << 8) | @as(u16, data[i + 1]);
            i += 2;
            const uni: u32 = if (u := lookupDbcsDecode(table, word)) u32(u) else 0xFFFD;
            let buf: [4]u8 = [0, 0, 0, 0];
            const n = encodeCodepoint(uni, &buf);
            if (n > 0) try out.appendSlice(alloc, buf[0..n]);
            continue;
        }
        try out.appendSlice(alloc, "\xEF\xBF\xBD");
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn encodeDbcs(alloc: std.mem.Allocator, cp: u32, utf8_str: []const u8, replacement: u8): ![]u8 {
    const table = dbcsTable(cp);
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        const ucp = d.codepoint;
        i += if (d.len > 0) d.len else 1;
        if (ucp < 0x80) {
            try out.append(alloc, @intCast(ucp));
            continue;
        }
        if (cp == CP_SHIFT_JIS && ucp >= 0xFF61 && ucp <= 0xFF9F) {
            try out.append(alloc, @intCast(0xA1 + (ucp - 0xFF61)));
            continue;
        }
        if (ucp <= 0xFFFF) {
            if (word := lookupDbcsEncode(table, @intCast(ucp))) {
                try out.append(alloc, @intCast((word >> 8) & 0xFF));
                try out.append(alloc, @intCast(word & 0xFF));
                continue;
            }
        }
        try out.append(alloc, replacement);
    }
    return out.toOwnedSlice(alloc);
}
