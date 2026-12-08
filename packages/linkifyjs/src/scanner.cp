import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import {
    CustomScheme,
    isKnownTld,
    isKnownSlashScheme,
    isKnownNoSlashScheme,
    eqAsciiIgnoreCase,
} from "./tlds.cp";
const std = @import("std");

pub enum TextTokenKind {
    nl,
    ws,
    dot,
    colon,
    slash,
    at,
    query,
    hash,
    open_paren,
    close_paren,
    open_bracket,
    close_bracket,
    open_brace,
    close_brace,
    punctuation,
    hyphen,
    underscore,
    plus,
    percent,
    equals,
    amp,
    tilde,
    num,
    domain,
    tld,
    localhost,
    scheme,
    slash_scheme,
    utf8_word,
    sym,
}

pub struct TextToken {
    kind: TextTokenKind,
    value: []const u8,
    start: usize,
    end: usize,
}

fn isAsciiWordChar(b: u8): bool {
    return isAlpha(b) || isDigit(b);
}

fn isDomainLabelChar(b: u8): bool {
    return isAlpha(b) || isDigit(b) || b == '-';
}

fn isPunctuationByte(b: u8): bool {
    return b == ',' || b == ';' || b == '!' || b == '"' || b == '\'' || b == '<' || b == '>';
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (ch of s) {
        if (!isDigit(ch)) return false;
    }
    return true;
}

pub fn isNonAsciiWordCodepoint(cp: u32): bool {
    if (cp < 0x80) return false;
    // Exclude C0/C1 controls, whitespace, and common Unicode punctuation/brackets
    if (cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000) return false;
    if (cp >= 0x2010 && cp <= 0x2027) return false;
    if (cp >= 0x3001 && cp <= 0x301F) return false;
    if (cp >= 0xFF01 && cp <= 0xFF0F) return false;
    if (cp >= 0xFF1A && cp <= 0xFF20) return false;
    return true;
}

pub fn scanTokens(alloc: std.mem.Allocator, input: []const u8, custom_schemes: []const CustomScheme): ![]TextToken {
    let out: std.ArrayList(TextToken) = .empty;
    let i: usize = 0;

    while (i < input.len) {
        const b = input[i];
        if (b == '\r' || b == '\n') {
            const start = i;
            if (b == '\r' && i + 1 < input.len && input[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            try out.append(alloc, TextToken{ kind: .nl, value: input[start..i], start: start, end: i });
            continue;
        }
        if (isSpace(b)) {
            const start = i;
            while (i < input.len && isSpace(input[i]) && input[i] != '\r' && input[i] != '\n') : (i += 1) {}
            try out.append(alloc, TextToken{ kind: .ws, value: input[start..i], start: start, end: i });
            continue;
        }
        if (b == '.') { try out.append(alloc, TextToken{ kind: .dot, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == ':') { try out.append(alloc, TextToken{ kind: .colon, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '/') { try out.append(alloc, TextToken{ kind: .slash, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '@') { try out.append(alloc, TextToken{ kind: .at, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '?') { try out.append(alloc, TextToken{ kind: .query, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '#') { try out.append(alloc, TextToken{ kind: .hash, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '(') { try out.append(alloc, TextToken{ kind: .open_paren, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == ')') { try out.append(alloc, TextToken{ kind: .close_paren, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '[') { try out.append(alloc, TextToken{ kind: .open_bracket, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == ']') { try out.append(alloc, TextToken{ kind: .close_bracket, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '{') { try out.append(alloc, TextToken{ kind: .open_brace, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '}') { try out.append(alloc, TextToken{ kind: .close_brace, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '-') { try out.append(alloc, TextToken{ kind: .hyphen, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '_') { try out.append(alloc, TextToken{ kind: .underscore, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '+') { try out.append(alloc, TextToken{ kind: .plus, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '%') { try out.append(alloc, TextToken{ kind: .percent, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '=') { try out.append(alloc, TextToken{ kind: .equals, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '&') { try out.append(alloc, TextToken{ kind: .amp, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (b == '~') { try out.append(alloc, TextToken{ kind: .tilde, value: input[i .. i + 1], start: i, end: i + 1 }); i += 1; continue; }
        if (isPunctuationByte(b)) {
            try out.append(alloc, TextToken{ kind: .punctuation, value: input[i .. i + 1], start: i, end: i + 1 });
            i += 1;
            continue;
        }

        // ASCII word / number / domain / scheme
        if (isAsciiWordChar(b)) {
            const start = i;
            while (i < input.len && isAsciiWordChar(input[i])) : (i += 1) {}
            const word = input[start..i];
            let kind: TextTokenKind = .domain;
            if (isAllDigits(word)) {
                kind = .num;
            } else if (eqAsciiIgnoreCase(word, "localhost")) {
                kind = .localhost;
            } else if (i + 2 < input.len && input[i] == ':' && input[i + 1] == '/' && input[i + 2] == '/' && isKnownSlashScheme(word, custom_schemes)) {
                kind = .slash_scheme;
            } else if (i < input.len && input[i] == ':' && isKnownNoSlashScheme(word, custom_schemes)) {
                kind = .scheme;
            } else if (isKnownTld(word)) {
                kind = .tld;
            }
            try out.append(alloc, TextToken{ kind: kind, value: word, start: start, end: i });
            continue;
        }

        // Non-ASCII UTF-8 sequence
        if ((b & 0x80) != 0) {
            const start = i;
            const first_dec = decodeCodepoint(input, i);
            const first_step: usize = if (first_dec.len > 0) first_dec.len else 1;
            if (isNonAsciiWordCodepoint(first_dec.codepoint)) {
                i += first_step;
                while (i < input.len && (input[i] & 0x80) != 0) {
                    const d = decodeCodepoint(input, i);
                    if (!isNonAsciiWordCodepoint(d.codepoint)) break;
                    i += if (d.len > 0) d.len else 1;
                }
                try out.append(alloc, TextToken{ kind: .utf8_word, value: input[start..i], start: start, end: i });
            } else {
                i += first_step;
                try out.append(alloc, TextToken{ kind: .sym, value: input[start..i], start: start, end: i });
            }
            continue;
        }

        try out.append(alloc, TextToken{ kind: .sym, value: input[i .. i + 1], start: i, end: i + 1 });
        i += 1;
    }

    return out.toOwnedSlice(alloc);
}

pub fn isWordLikeToken(k: TextTokenKind): bool {
    return k == .domain || k == .tld || k == .num || k == .localhost || k == .scheme || k == .slash_scheme || k == .utf8_word;
}

pub fn isDomainPartToken(k: TextTokenKind): bool {
    return isWordLikeToken(k) || k == .hyphen;
}

pub fn isEmailLocalToken(k: TextTokenKind): bool {
    return isWordLikeToken(k) || k == .dot || k == .hyphen || k == .underscore || k == .plus || k == .percent;
}

pub fn isUrlTailToken(k: TextTokenKind): bool {
    return k != .ws && k != .nl && k != .punctuation && k != .sym;
}
