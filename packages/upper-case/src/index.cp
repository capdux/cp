// Source: npm/upper-case@3.0.0 (https://github.com/blakeembrey/change-case, MIT) | Upstream LOC: 43 -> CP LOC: 44 (102.3%)
const std = @import("std");
import { toUpperByte, eqIgnoreCase } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

fn startsWithAt(s: string, pos: usize, prefix: string): bool {
    return pos + prefix.len <= s.len && std.mem.eql(u8, s[pos .. pos + prefix.len], prefix);
}

fn upperCodepoint(cp: u32): u32 {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 0xE0 && cp <= 0xF6) || (cp >= 0xF8 && cp <= 0xFE)) return cp - 32;
    if (cp == 0xFF) return 0x178;
    if (cp >= 0x101 && cp <= 0x12F && (cp & 1) == 1) return cp - 1;
    return cp;
}

pub fn upperCase(allocator: std.mem.Allocator, str: string): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < str.len) {
        if (str[i] < 0x80) { try out.append(allocator, toUpperByte(str[i])); i += 1; continue; }
        const d = decodeCodepoint(str, i);
        if (!d.valid) { try out.append(allocator, str[i]); i += 1; continue; }
        let buf: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(@intCast(upperCodepoint(d.codepoint)), &buf) catch 0;
        try out.appendSlice(allocator, buf[0..n]);
        i += d.len;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn localeUpperCase(allocator: std.mem.Allocator, str: string, locale: string): ![]u8 {
    const is_tr = eqIgnoreCase(locale, "tr") || eqIgnoreCase(locale, "az");
    const is_lt = eqIgnoreCase(locale, "lt");
    if (!is_tr && !is_lt) return try upperCase(allocator, str);
    let tmp = std.ArrayList(u8).empty;
    defer tmp.deinit(allocator);
    let i: usize = 0;
    while (i < str.len) {
        if (is_tr && str[i] == 'i') { try tmp.appendSlice(allocator, "\u{0130}"); i += 1; } else if (is_lt && startsWithAt(str, i, "i\u{0307}\u{0300}")) { try tmp.appendSlice(allocator, "\u{00CC}"); i += 5; } else if (is_lt && startsWithAt(str, i, "i\u{0307}\u{0301}")) { try tmp.appendSlice(allocator, "\u{00CD}"); i += 5; } else if (is_lt && startsWithAt(str, i, "i\u{0307}\u{0303}")) { try tmp.appendSlice(allocator, "\u{0128}"); i += 5; } else if (is_lt && startsWithAt(str, i, "i\u{0307}")) { try tmp.append(allocator, 'I'); i += 3; } else if (is_lt && startsWithAt(str, i, "j\u{0307}")) { try tmp.append(allocator, 'J'); i += 3; } else if (is_lt && startsWithAt(str, i, "\u{012F}\u{0307}")) { try tmp.appendSlice(allocator, "\u{012E}"); i += 4; } else { try tmp.append(allocator, str[i]); i += 1; }
    }
    return try upperCase(allocator, tmp.items);
}
