import { isDigit, isSpace } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
import { isPosixClass, isHexDigit, onigHexVal, isWordByte } from "./unicode.cp";
const std = @import("std");

pub enum TokenType {
    alternator, assertion, backreference, character, character_class_close,
    character_class_hyphen, character_class_intersector, character_class_open,
    character_set, directive, group_close, group_open, named_callout, quantifier, subroutine,
}
pub enum TokenCharacterSetKind { any, digit, dot, hex, newline, posix, property, space, text_segment, word }
pub enum TokenDirectiveKind { flags, keep }
pub enum TokenGroupOpenKind { absence_repeater, atomic, capturing, group, lookahead, lookbehind }
pub enum TokenQuantifierKind { greedy, lazy, possessive }
pub enum TokenNamedCalloutKind { count, cmp, err, fail, max, mismatch, skip, total_count, custom }

pub struct FlagProperties {
    ignore_case: bool = false, dot_all: bool = false, extended: bool = false,
    digit_is_ascii: bool = false, posix_is_ascii: bool = false, space_is_ascii: bool = false,
    word_is_ascii: bool = false, text_segment_grapheme: bool = false, text_segment_word: bool = false,
}
pub struct TokenizeRules { capture_group: bool = false, singleline: bool = false }
pub struct TokenizeOptions { flags: []const u8 = "", rules: TokenizeRules = TokenizeRules{} }

pub struct Token {
    kind: TokenType, raw: []const u8, value: u32 = 0, negate: bool = false, name: []const u8 = "",
    min: u32 = 0, max: u32 = 0, has_max: bool = false, quantifier_kind: TokenQuantifierKind = .greedy,
    charset_kind: TokenCharacterSetKind = .dot, group_kind: TokenGroupOpenKind = .group,
    directive_kind: TokenDirectiveKind = .keep, callout_kind: TokenNamedCalloutKind = .custom,
    enable_flags: []const u8 = "", disable_flags: []const u8 = "",
}
pub struct TokenizeResult { tokens: []Token, flags: FlagProperties }

pub fn parseFlagsString(flags_str: []const u8): FlagProperties {
    let f = FlagProperties{};
    let i: usize = 0;
    while (i < flags_str.len) : (i += 1) {
        const ch = flags_str[i];
        if (ch == 'i') { f.ignore_case = true; }
        else if (ch == 'm') { f.dot_all = true; }
        else if (ch == 'x') { f.extended = true; }
        else if (ch == 'D') { f.digit_is_ascii = true; }
        else if (ch == 'P') { f.posix_is_ascii = true; }
        else if (ch == 'S') { f.space_is_ascii = true; }
        else if (ch == 'W') { f.word_is_ascii = true; }
        else if (ch == 'y' && i + 3 < flags_str.len && flags_str[i + 1] == '{' && flags_str[i + 3] == '}') {
            if (flags_str[i + 2] == 'g') f.text_segment_grapheme = true;
            if (flags_str[i + 2] == 'w') f.text_segment_word = true;
            i += 3;
        }
    }
    return f;
}

pub fn formatFlagsString(alloc: std.mem.Allocator, f: FlagProperties): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    if (f.ignore_case) try out.append(alloc, 'i');
    if (f.dot_all) try out.append(alloc, 'm');
    if (f.extended) try out.append(alloc, 'x');
    if (f.digit_is_ascii) try out.append(alloc, 'D');
    if (f.posix_is_ascii) try out.append(alloc, 'P');
    if (f.space_is_ascii) try out.append(alloc, 'S');
    if (f.word_is_ascii) try out.append(alloc, 'W');
    if (f.text_segment_grapheme) try out.appendSlice(alloc, "y{g}");
    if (f.text_segment_word) try out.appendSlice(alloc, "y{w}");
    return out.toOwnedSlice(alloc);
}

fn parseUint(s: []const u8): u32? {
    if (s.len == 0) return null;
    let v: u32 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return null;
        v = v *| 10 +| u32(ch - '0');
    }
    return v;
}

fn classifyCallout(name: []const u8): TokenNamedCalloutKind {
    if (std.mem.eql(u8, name, "FAIL")) return .fail;
    if (std.mem.eql(u8, name, "MISMATCH")) return .mismatch;
    if (std.mem.eql(u8, name, "SKIP")) return .skip;
    if (std.mem.eql(u8, name, "MAX")) return .max;
    if (std.mem.eql(u8, name, "COUNT")) return .count;
    if (std.mem.eql(u8, name, "TOTAL_COUNT")) return .total_count;
    if (std.mem.eql(u8, name, "CMP")) return .cmp;
    if (std.mem.eql(u8, name, "ERROR")) return .err;
    return .custom;
}

pub fn tokenize(alloc: std.mem.Allocator, pattern: []const u8, options: TokenizeOptions): !TokenizeResult {
    let flags = parseFlagsString(options.flags);
    if (options.rules.singleline) flags.dot_all = true;
    let tokens: std.ArrayList(Token) = .empty;
    let cc_depth: usize = 0;
    let i: usize = 0;

    while (i < pattern.len) {
        const ch = pattern[i];
        if (cc_depth == 0 && flags.extended) {
            if (isSpace(ch)) { i += 1; continue; }
            if (ch == '#') {
                while (i < pattern.len && pattern[i] != '\n') : (i += 1) {}
                continue;
            }
        }
        if (cc_depth > 0) {
            if (ch == ']') {
                try tokens.append(alloc, Token{ kind: .character_class_close, raw: pattern[i .. i + 1] });
                cc_depth -= 1;
                i += 1;
                continue;
            }
            if (ch == '[' && i + 1 < pattern.len && pattern[i + 1] == ':') {
                let j = i + 2;
                let neg = false;
                if (j < pattern.len && pattern[j] == '^') { neg = true; j += 1; }
                const name_start = j;
                while (j < pattern.len && pattern[j] != ':') : (j += 1) {}
                if (j + 1 < pattern.len && pattern[j] == ':' && pattern[j + 1] == ']') {
                    const pname = pattern[name_start..j];
                    if (isPosixClass(pname)) {
                        try tokens.append(alloc, Token{ kind: .character_set, raw: pattern[i .. j + 2], charset_kind: .posix, name: pname, negate: neg });
                        i = j + 2;
                        continue;
                    }
                }
            }
            if (ch == '[') {
                let neg = false;
                let end = i + 1;
                if (end < pattern.len && pattern[end] == '^') { neg = true; end += 1; }
                try tokens.append(alloc, Token{ kind: .character_class_open, raw: pattern[i..end], negate: neg });
                cc_depth += 1;
                i = end;
                continue;
            }
            if (ch == '&' && i + 1 < pattern.len && pattern[i + 1] == '&') {
                try tokens.append(alloc, Token{ kind: .character_class_intersector, raw: pattern[i .. i + 2] });
                i += 2;
                continue;
            }
            if (ch == '-') {
                try tokens.append(alloc, Token{ kind: .character_class_hyphen, raw: pattern[i .. i + 1], value: '-' });
                i += 1;
                continue;
            }
        }
        if (ch == '\\' && i + 1 < pattern.len) {
            const next = pattern[i + 1];
            const start = i;
            if (cc_depth == 0) {
                if (next == 'A' || next == 'z' || next == 'Z' || next == 'G' || next == 'b' || next == 'B' || next == 'y' || next == 'Y') {
                    try tokens.append(alloc, Token{ kind: .assertion, raw: pattern[start .. start + 2], name: pattern[start .. start + 2] });
                    i += 2; continue;
                }
                if (next == 'K') {
                    try tokens.append(alloc, Token{ kind: .directive, raw: pattern[start .. start + 2], directive_kind: .keep });
                    i += 2; continue;
                }
                if (next == 'R' || next == 'X' || next == 'N' || next == 'O') {
                    const ck: TokenCharacterSetKind = if (next == 'R') .newline else if (next == 'X') .text_segment else if (next == 'N') .dot else .any;
                    try tokens.append(alloc, Token{ kind: .character_set, raw: pattern[start .. start + 2], charset_kind: ck });
                    i += 2; continue;
                }
                if ((next == 'k' || next == 'g') && i + 2 < pattern.len && (pattern[i + 2] == '<' || pattern[i + 2] == '\'')) {
                    const close_ch: u8 = if (pattern[i + 2] == '<') '>' else '\'';
                    let j = i + 3;
                    while (j < pattern.len && pattern[j] != close_ch) : (j += 1) {}
                    const end = if (j < pattern.len) j + 1 else j;
                    const tk: TokenType = if (next == 'k') .backreference else .subroutine;
                    try tokens.append(alloc, Token{ kind: tk, raw: pattern[start..end], name: pattern[i + 3 .. j] });
                    i = end; continue;
                }
                if (next >= '1' && next <= '9') {
                    let j = i + 1;
                    while (j < pattern.len && isDigit(pattern[j])) : (j += 1) {}
                    const num = parseUint(pattern[i + 1 .. j]) ?? 0;
                    try tokens.append(alloc, Token{ kind: .backreference, raw: pattern[start..j], name: pattern[i + 1 .. j], value: num });
                    i = j; continue;
                }
            }
            if (next == 'd' || next == 'D' || next == 'w' || next == 'W' || next == 's' || next == 'S' || next == 'h' || next == 'H') {
                const ckind: TokenCharacterSetKind = if (next == 'd' || next == 'D') .digit else if (next == 'w' || next == 'W') .word else if (next == 's' || next == 'S') .space else .hex;
                const neg = (next == 'D' || next == 'W' || next == 'S' || next == 'H');
                try tokens.append(alloc, Token{ kind: .character_set, raw: pattern[start .. start + 2], charset_kind: ckind, negate: neg });
                i += 2; continue;
            }
            if ((next == 'p' || next == 'P') && i + 2 < pattern.len && pattern[i + 2] == '{') {
                let j = i + 3;
                let neg = (next == 'P');
                if (j < pattern.len && pattern[j] == '^') { neg = !neg; j += 1; }
                const name_start = j;
                while (j < pattern.len && pattern[j] != '}') : (j += 1) {}
                const end = if (j < pattern.len) j + 1 else j;
                try tokens.append(alloc, Token{ kind: .character_set, raw: pattern[start..end], charset_kind: .property, name: pattern[name_start..j], negate: neg });
                i = end; continue;
            }
            if (next == 'x' && i + 2 < pattern.len && pattern[i + 2] == '{') {
                let j = i + 3;
                let cp: u32 = 0;
                while (j < pattern.len && pattern[j] != '}') : (j += 1) {
                    if (isHexDigit(pattern[j])) cp = (cp << 4) | onigHexVal(pattern[j]);
                }
                const end = if (j < pattern.len) j + 1 else j;
                try tokens.append(alloc, Token{ kind: .character, raw: pattern[start..end], value: cp });
                i = end; continue;
            }
            if (next == 'x' && i + 3 < pattern.len && isHexDigit(pattern[i + 2]) && isHexDigit(pattern[i + 3])) {
                const cp = (onigHexVal(pattern[i + 2]) << 4) | onigHexVal(pattern[i + 3]);
                try tokens.append(alloc, Token{ kind: .character, raw: pattern[start .. start + 4], value: cp });
                i += 4; continue;
            }
            if (next == 'u' && i + 5 < pattern.len && isHexDigit(pattern[i + 2]) && isHexDigit(pattern[i + 3]) && isHexDigit(pattern[i + 4]) && isHexDigit(pattern[i + 5])) {
                const cp = (onigHexVal(pattern[i + 2]) << 12) | (onigHexVal(pattern[i + 3]) << 8) | (onigHexVal(pattern[i + 4]) << 4) | onigHexVal(pattern[i + 5]);
                try tokens.append(alloc, Token{ kind: .character, raw: pattern[start .. start + 6], value: cp });
                i += 6; continue;
            }
            const esc_val: u32 = if (next == 't') 0x09 else if (next == 'n') 0x0A else if (next == 'v') 0x0B else if (next == 'f') 0x0C else if (next == 'r') 0x0D else if (next == 'a') 0x07 else if (next == 'e') 0x1B else if (next == '0') 0x00 else u32(next);
            try tokens.append(alloc, Token{ kind: .character, raw: pattern[start .. start + 2], value: esc_val });
            i += 2; continue;
        }
        if (cc_depth == 0) {
            if (ch == '[') {
                let neg = false;
                let end = i + 1;
                if (end < pattern.len && pattern[end] == '^') { neg = true; end += 1; }
                try tokens.append(alloc, Token{ kind: .character_class_open, raw: pattern[i..end], negate: neg });
                cc_depth += 1; i = end; continue;
            }
            if (ch == '|') { try tokens.append(alloc, Token{ kind: .alternator, raw: pattern[i .. i + 1] }); i += 1; continue; }
            if (ch == '^' || ch == '$') { try tokens.append(alloc, Token{ kind: .assertion, raw: pattern[i .. i + 1], name: pattern[i .. i + 1] }); i += 1; continue; }
            if (ch == '.') { try tokens.append(alloc, Token{ kind: .character_set, raw: pattern[i .. i + 1], charset_kind: .dot }); i += 1; continue; }
            if (ch == ')') { try tokens.append(alloc, Token{ kind: .group_close, raw: pattern[i .. i + 1] }); i += 1; continue; }
            if (ch == '*' || ch == '+' || ch == '?') {
                const qmin: u32 = if (ch == '+') 1 else 0;
                const has_max = (ch == '?');
                const qmax: u32 = if (ch == '?') 1 else 0;
                let qkind: TokenQuantifierKind = .greedy;
                let end = i + 1;
                if (end < pattern.len && pattern[end] == '?') { qkind = .lazy; end += 1; }
                else if (end < pattern.len && pattern[end] == '+') { qkind = .possessive; end += 1; }
                try tokens.append(alloc, Token{ kind: .quantifier, raw: pattern[i..end], min: qmin, max: qmax, has_max: has_max, quantifier_kind: qkind });
                i = end; continue;
            }
            if (ch == '{') {
                let j = i + 1;
                const min_start = j;
                while (j < pattern.len && isDigit(pattern[j])) : (j += 1) {}
                const min_slice = pattern[min_start..j];
                let has_comma = false;
                let max_slice: []const u8 = "";
                if (j < pattern.len && pattern[j] == ',') {
                    has_comma = true;
                    j += 1;
                    const max_start = j;
                    while (j < pattern.len && isDigit(pattern[j])) : (j += 1) {}
                    max_slice = pattern[max_start..j];
                }
                if (j < pattern.len && pattern[j] == '}' && (min_slice.len > 0 || max_slice.len > 0)) {
                    const qmin = parseUint(min_slice) ?? 0;
                    const has_max = !has_comma || max_slice.len > 0;
                    const qmax = if (!has_comma) qmin else (parseUint(max_slice) ?? 0);
                    let end = j + 1;
                    let qkind: TokenQuantifierKind = .greedy;
                    if (end < pattern.len && pattern[end] == '?') { qkind = .lazy; end += 1; }
                    else if (end < pattern.len && pattern[end] == '+') { qkind = .possessive; end += 1; }
                    try tokens.append(alloc, Token{ kind: .quantifier, raw: pattern[i..end], min: qmin, max: qmax, has_max: has_max, quantifier_kind: qkind });
                    i = end; continue;
                }
            }
            if (ch == '(') {
                if (i + 1 < pattern.len && pattern[i + 1] == '*') {
                    let j = i + 2;
                    const cname_start = j;
                    while (j < pattern.len && isWordByte(pattern[j])) : (j += 1) {}
                    const cname = pattern[cname_start..j];
                    while (j < pattern.len && pattern[j] != ')') : (j += 1) {}
                    const end = if (j < pattern.len) j + 1 else j;
                    try tokens.append(alloc, Token{ kind: .named_callout, raw: pattern[i..end], name: cname, callout_kind: classifyCallout(cname) });
                    i = end; continue;
                }
                if (i + 1 < pattern.len && pattern[i + 1] == '?') {
                    const c2 = if (i + 2 < pattern.len) pattern[i + 2] else 0;
                    if (c2 == '#') {
                        let j = i + 3;
                        while (j < pattern.len && pattern[j] != ')') : (j += 1) {
                            if (pattern[j] == '\\' && j + 1 < pattern.len) j += 1;
                        }
                        i = if (j < pattern.len) j + 1 else j;
                        continue;
                    }
                    if (c2 == ':') { try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. i + 3], group_kind: .group }); i += 3; continue; }
                    if (c2 == '>') { try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. i + 3], group_kind: .atomic }); i += 3; continue; }
                    if (c2 == '=' || c2 == '!') { try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. i + 3], group_kind: .lookahead, negate: c2 == '!' }); i += 3; continue; }
                    if (c2 == '<' && i + 3 < pattern.len && (pattern[i + 3] == '=' || pattern[i + 3] == '!')) {
                        try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. i + 4], group_kind: .lookbehind, negate: pattern[i + 3] == '!' });
                        i += 4; continue;
                    }
                    if (c2 == '<' || c2 == '\'') {
                        const close_ch: u8 = if (c2 == '<') '>' else '\'';
                        let j = i + 3;
                        while (j < pattern.len && pattern[j] != close_ch) : (j += 1) {}
                        const end = if (j < pattern.len) j + 1 else j;
                        try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i..end], group_kind: .capturing, name: pattern[i + 3 .. j] });
                        i = end; continue;
                    }
                    if (c2 == '~') {
                        let end = i + 3;
                        if (end < pattern.len && pattern[end] == '|') end += 1;
                        try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i..end], group_kind: .absence_repeater });
                        i = end; continue;
                    }
                    let j = i + 2;
                    let dash_pos: usize? = null;
                    while (j < pattern.len && pattern[j] != ':' && pattern[j] != ')') : (j += 1) {
                        if (pattern[j] == '-') dash_pos = j;
                    }
                    const en = if (dp := dash_pos) pattern[i + 2 .. dp] else pattern[i + 2 .. j];
                    const dis = if (dp := dash_pos) pattern[dp + 1 .. j] else "";
                    if (j < pattern.len && pattern[j] == ')') {
                        try tokens.append(alloc, Token{ kind: .directive, raw: pattern[i .. j + 1], directive_kind: .flags, enable_flags: en, disable_flags: dis });
                        i = j + 1; continue;
                    }
                    if (j < pattern.len && pattern[j] == ':') {
                        try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. j + 1], group_kind: .group, enable_flags: en, disable_flags: dis });
                        i = j + 1; continue;
                    }
                }
                const gkind: TokenGroupOpenKind = if (options.rules.capture_group) .group else .capturing;
                try tokens.append(alloc, Token{ kind: .group_open, raw: pattern[i .. i + 1], group_kind: gkind });
                i += 1; continue;
            }
        }
        const decoded = decodeCodepoint(pattern, i);
        const step: usize = if (decoded.len > 0) decoded.len else 1;
        try tokens.append(alloc, Token{ kind: .character, raw: pattern[i .. i + step], value: decoded.codepoint });
        i += step;
    }

    return TokenizeResult{ tokens: try tokens.toOwnedSlice(alloc), flags: flags };
}
