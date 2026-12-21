// Utility helpers for html-to-text (trimming, Roman/letter list markers, entities, brackets, paths)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { unescapeHtml } from "cap:html";
import { EncodeRule, HtmlToTextError } from "./options.cp";

pub fn trimCharacter(str: []const u8, ch: u8): []const u8 {
    let start: usize = 0;
    let end: usize = str.len;
    while (start < end && str[start] == ch) start += 1;
    while (end > start && str[end - 1] == ch) end -= 1;
    return str[start..end];
}

pub fn trimCharacterEnd(str: []const u8, ch: u8): []const u8 {
    let end: usize = str.len;
    while (end > 0 && str[end - 1] == ch) end -= 1;
    return str[0..end];
}

/// Convert a positive 1-based number to a letter sequence (1 -> a, 26 -> z, 27 -> aa).
pub fn numberToLetterSequence(alloc: std.mem.Allocator, num: usize, base_char: u8, base: usize): ([]u8) ! HtmlToTextError {
    if (num == 0 || base == 0) return unsafe { alloc.dupe(u8, "") };
    let digits = OwnedBytes.init(alloc);
    let n = num;
    while (n > 0) {
        const rem = (n - 1) % base;
        try digits.appendByte(base_char + @as(u8, @intCast(rem)));
        n = (n - 1) / base;
    }
    let out = try unsafe { alloc.alloc(u8, digits.items.len) };
    for (i of 0..digits.items.len) {
        out[i] = digits.items[digits.items.len - 1 - i];
    }
    return out;
}

const ROMAN_I: []const u8 = "IXCM";
const ROMAN_V: []const u8 = "VLD";

/// Convert a positive integer (1..3999) into an uppercase Roman numeral string.
pub fn numberToRoman(alloc: std.mem.Allocator, num: usize): ([]u8) ! HtmlToTextError {
    if (num == 0 || num >= 4000) {
        return std.fmt.allocPrint(alloc, "{d}", .{ num });
    }
    let out = OwnedBytes.init(alloc);
    let n = num;
    let place: usize = 0;
    let parts: [4][4]u8 = undefined;
    let lens: [4]usize = [0, 0, 0, 0];
    while (n > 0 && place < 4) {
        const d = n % 10;
        let len: usize = 0;
        if (d == 9 && place < 3) {
            parts[place][0] = ROMAN_I[place];
            parts[place][1] = ROMAN_I[place + 1];
            len = 2;
        } else if (d == 4 && place < 3) {
            parts[place][0] = ROMAN_I[place];
            parts[place][1] = ROMAN_V[place];
            len = 2;
        } else {
            let rem = d;
            if (rem >= 5 && place < 3) {
                parts[place][len] = ROMAN_V[place];
                len += 1;
                rem -= 5;
            }
            while (rem > 0) {
                parts[place][len] = ROMAN_I[place];
                len += 1;
                rem -= 1;
            }
        }
        lens[place] = len;
        n /= 10;
        place += 1;
    }
    let p = place;
    while (p > 0) {
        p -= 1;
        if (lens[p] > 0) {
            try out.appendSlice(parts[p][0..lens[p]]);
        }
    }
    return out.toOwnedSlice();
}

pub fn asciiUpper(alloc: std.mem.Allocator, s: []const u8): ([]u8) ! HtmlToTextError {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        const c = s[i];
        out[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
    }
    return out;
}

pub fn asciiLower(alloc: std.mem.Allocator, s: []const u8): ([]u8) ! HtmlToTextError {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        const c = s[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return out;
}

pub fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}

/// Decode HTML named and numeric character references using `cap:html`'s `unescapeHtml`.
pub fn decodeEntitiesAlloc(alloc: std.mem.Allocator, src: []const u8): ([]u8) ! HtmlToTextError {
    if (src.len == 0) return unsafe { alloc.dupe(u8, "") };
    let buf = try unsafe { alloc.alloc(u8, src.len + 16) };
    if (decoded := unescapeHtml(src, buf)) {
        const res = try unsafe { alloc.dupe(u8, decoded) };
        unsafe { alloc.free(buf); }
        return res;
    }
    unsafe { alloc.free(buf); }
    return unsafe { alloc.dupe(u8, src) };
}

pub fn withBrackets(
    alloc: std.mem.Allocator,
    str: []const u8,
    use_brackets: bool,
    left: []const u8,
    right: []const u8,
): ([]u8) ! HtmlToTextError {
    if (!use_brackets) return unsafe { alloc.dupe(u8, str) };
    return std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ left, str, right });
}

/// Rewrite a relative path using `base_url` (preserving absolute URLs and protocol-relative URLs).
pub fn rewritePath(alloc: std.mem.Allocator, path: []const u8, base_url: ([]const u8)?): ([]u8) ! HtmlToTextError {
    const trimmed = trimCharacter(path, ' ');
    if (base := base_url) {
        if (trimmed.len > 0 && trimmed[0] == '/') {
            if (trimmed.len >= 2 && trimmed[1] == '/') {
                return unsafe { alloc.dupe(u8, trimmed) };
            }
            const clean_base = trimCharacterEnd(base, '/');
            return std.fmt.allocPrint(alloc, "{s}{s}", .{ clean_base, trimmed });
        }
    }
    return unsafe { alloc.dupe(u8, trimmed) };
}

/// Check whether a table's `class` / `id` attributes match any entry in `tables` selectors.
pub fn isDataTableMatch(class_attr: ([]const u8)?, id_attr: ([]const u8)?, tables: []const []const u8): bool {
    for (sel of tables) {
        if (sel.len == 0) continue;
        if (sel[0] == '.') {
            const want = sel[1..];
            if (cls := class_attr) {
                let it = std.mem.tokenizeAny(u8, cls, " \t\r\n");
                while (tok := it.next()) {
                    if (std.mem.eql(u8, tok, want)) return true;
                }
            }
        } else if (sel[0] == '#') {
            const want = sel[1..];
            if (id := id_attr) {
                if (std.mem.eql(u8, id, want)) return true;
            }
        }
    }
    return false;
}

/// Apply `encode_characters` replacement rules sequentially to a string.
pub fn applyEncodeRules(alloc: std.mem.Allocator, src: []const u8, rules: []const EncodeRule): ([]u8) ! HtmlToTextError {
    if (rules.len == 0 || src.len == 0) return unsafe { alloc.dupe(u8, src) };
    let current = try unsafe { alloc.dupe(u8, src) };
    for (rule of rules) {
        if (rule.from.len == 0) continue;
        let next = OwnedBytes.init(alloc);
        let pos: usize = 0;
        while (pos < current.len) {
            if (std.mem.startsWith(u8, current[pos..], rule.from)) {
                try next.appendSlice(rule.to);
                pos += rule.from.len;
            } else {
                try next.appendByte(current[pos]);
                pos += 1;
            }
        }
        unsafe { alloc.free(current); }
        current = try next.toOwnedSlice();
    }
    return current;
}
