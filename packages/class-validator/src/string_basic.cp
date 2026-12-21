// String validators (Part 1): text, encoding, numeric formats, lengths, widths, colors, and regex matching.
import {
    isAlpha as asciiIsAlpha,
    isAlnum as asciiIsAlnum,
    isDigit,
    isHexDigit,
    isAscii as asciiIsAscii,
    isSpace,
    toLowerByte,
    toUpperByte,
    strEq,
    eqIgnoreCase,
    trim,
} from "cap:ascii";
import { decodeCodepoint, countCodepoints } from "cap:utf8";
import { Value } from "./value.cp";
import { ValidationOptions, ValidationArguments, registerRule } from "./metadata.cp";
const std = @import("std");

pub const CONTAINS: string = "contains";
pub const NOT_CONTAINS: string = "notContains";
pub const IS_ALPHA: string = "isAlpha";
pub const IS_ALPHANUMERIC: string = "isAlphanumeric";
pub const IS_ASCII: string = "isAscii";
pub const IS_BASE32: string = "isBase32";
pub const IS_BASE58: string = "isBase58";
pub const IS_BASE64: string = "isBase64";
pub const IS_BOOLEAN_STRING: string = "isBooleanString";
pub const IS_NUMBER_STRING: string = "isNumberString";
pub const IS_DECIMAL: string = "isDecimal";
pub const IS_OCTAL: string = "isOctal";
pub const IS_HEXADECIMAL: string = "isHexadecimal";
pub const IS_BYTE_LENGTH: string = "isByteLength";
pub const LENGTH: string = "length";
pub const MIN_LENGTH: string = "minLength";
pub const MAX_LENGTH: string = "maxLength";
pub const IS_LOWERCASE: string = "isLowercase";
pub const IS_UPPERCASE: string = "isUppercase";
pub const IS_FULL_WIDTH: string = "isFullWidth";
pub const IS_HALF_WIDTH: string = "isHalfWidth";
pub const IS_VARIABLE_WIDTH: string = "isVariableWidth";
pub const IS_MULTIBYTE: string = "isMultibyte";
pub const IS_SURROGATE_PAIR: string = "isSurrogatePair";
pub const IS_HEX_COLOR: string = "isHexColor";
pub const IS_RGB_COLOR: string = "isRgbColor";
pub const IS_HSL: string = "isHsl";
pub const MATCHES: string = "matches";

pub fn contains(value: Value, seed: string): bool {
    if (value.kind != .String) return false;
    return std.mem.indexOf(u8, value.str_val, seed) != null;
}

pub fn notContains(value: Value, seed: string): bool {
    if (value.kind != .String) return false;
    return std.mem.indexOf(u8, value.str_val, seed) == null;
}

pub fn isAlpha(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    for (c of value.str_val) {
        if (!asciiIsAlpha(c)) return false;
    }
    return true;
}

pub fn isAlphanumeric(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    for (c of value.str_val) {
        if (!asciiIsAlnum(c)) return false;
    }
    return true;
}

pub fn isAscii(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    return asciiIsAscii(value.str_val);
}

pub fn isBase32(value: Value, crockford: bool): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    if (crockford) {
        for (c of s) {
            let u = toUpperByte(c);
            let ok = (u >= '0' && u <= '9') ||
                (u >= 'A' && u <= 'Z' && u != 'I' && u != 'L' && u != 'O' && u != 'U');
            if (!ok) return false;
        }
        return true;
    }
    if (s.len % 8 != 0) return false;
    let pad_started = false;
    let pad_count: usize = 0;
    for (c of s) {
        if (c == '=') {
            pad_started = true;
            pad_count += 1;
            if (pad_count > 6) return false;
        } else {
            if (pad_started) return false;
            let ok = (c >= 'A' && c <= 'Z') || (c >= '2' && c <= '7');
            if (!ok) return false;
        }
    }
    return pad_count == 0 || pad_count == 1 || pad_count == 3 || pad_count == 4 || pad_count == 6;
}

pub fn isBase58(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    for (c of value.str_val) {
        let ok = (c >= '1' && c <= '9') ||
            (c >= 'A' && c <= 'H') ||
            (c >= 'J' && c <= 'N') ||
            (c >= 'P' && c <= 'Z') ||
            (c >= 'a' && c <= 'k') ||
            (c >= 'm' && c <= 'z');
        if (!ok) return false;
    }
    return true;
}

pub fn isBase64(value: Value, urlSafe: bool): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    if (s.len == 0) return true;
    if (urlSafe) {
        for (c of s) {
            let ok = asciiIsAlnum(c) || c == '-' || c == '_';
            if (!ok) return false;
        }
        return true;
    }
    if (s.len % 4 != 0) return false;
    let pad_count: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (c == '=') {
            pad_count += 1;
            if (pad_count > 2 || i < s.len - 2) return false;
        } else {
            if (pad_count > 0) return false;
            let ok = asciiIsAlnum(c) || c == '+' || c == '/';
            if (!ok) return false;
        }
    }
    return true;
}

pub fn isBooleanString(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    return strEq(s, "true") || strEq(s, "false") || strEq(s, "1") || strEq(s, "0");
}

pub fn isNumberString(value: Value, noSymbols: bool): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    if (!noSymbols && (s[0] == '+' || s[0] == '-')) {
        if (s.len == 1) return false;
        i = 1;
    }
    let saw_dot = false;
    let saw_digit = false;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (isDigit(c)) {
            saw_digit = true;
        } else if (!noSymbols && c == '.' && !saw_dot) {
            saw_dot = true;
        } else {
            return false;
        }
    }
    return saw_digit;
}

pub struct IsDecimalOptions {
    force_decimal: bool = false,
    decimal_digits_min: usize = 1,
    decimal_digits_max: usize? = null,
}

pub fn isDecimal(value: Value, opts: IsDecimalOptions): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = trim(value.str_val);
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[0] == '+' || s[0] == '-') {
        i = 1;
        if (i >= s.len) return false;
    }
    let int_digits: usize = 0;
    let frac_digits: usize = 0;
    let saw_dot = false;
    while (i < s.len) : (i += 1) {
        let c = s[i];
        if (isDigit(c)) {
            if (saw_dot) frac_digits += 1 else int_digits += 1;
        } else if (c == '.' && !saw_dot) {
            saw_dot = true;
        } else {
            return false;
        }
    }
    if (int_digits == 0 && frac_digits == 0) return false;
    if (opts.force_decimal && !saw_dot) return false;
    if (saw_dot) {
        if (frac_digits < opts.decimal_digits_min) return false;
        if (max_d := opts.decimal_digits_max) {
            if (frac_digits > max_d) return false;
        }
    }
    return true;
}

pub fn isOctal(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    if (s.len >= 2 && s[0] == '0' && (s[1] == 'o' || s[1] == 'O')) {
        if (s.len == 2) return false;
        i = 2;
    }
    while (i < s.len) : (i += 1) {
        if (s[i] < '0' || s[i] > '7') return false;
    }
    return true;
}

pub fn isHexadecimal(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        if (s.len == 2) return false;
        i = 2;
    } else if (s.len >= 2 && s[0] == '0' && (s[1] == 'h' || s[1] == 'H')) {
        if (s.len == 2) return false;
        i = 2;
    }
    while (i < s.len) : (i += 1) {
        if (!isHexDigit(s[i])) return false;
    }
    return true;
}

pub fn isByteLength(value: Value, minBytes: usize, maxBytes: usize?): bool {
    if (value.kind != .String) return false;
    let blen = value.str_val.len;
    if (blen < minBytes) return false;
    if (mx := maxBytes) {
        if (blen > mx) return false;
    }
    return true;
}

pub fn length(value: Value, minLen: usize, maxLen: usize?): bool {
    if (value.kind != .String) return false;
    let clen = countCodepoints(value.str_val);
    if (clen < minLen) return false;
    if (mx := maxLen) {
        if (clen > mx) return false;
    }
    return true;
}

pub fn minLength(value: Value, minLen: usize): bool {
    return length(value, minLen, null);
}

pub fn maxLength(value: Value, maxLen: usize): bool {
    return length(value, 0, maxLen);
}

pub fn isLowercase(value: Value): bool {
    if (value.kind != .String) return false;
    for (c of value.str_val) {
        if (c >= 'A' && c <= 'Z') return false;
    }
    return true;
}

pub fn isUppercase(value: Value): bool {
    if (value.kind != .String) return false;
    for (c of value.str_val) {
        if (c >= 'a' && c <= 'z') return false;
    }
    return true;
}

fn isFullWidthCodepoint(cp: u32): bool {
    return (cp >= 0x1100 && cp <= 0x115F) ||
        (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
        (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE10 && cp <= 0xFE19) ||
        (cp >= 0xFE30 && cp <= 0xFE6F) ||
        (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) ||
        (cp >= 0x20000 && cp <= 0x2FFFD) ||
        (cp >= 0x30000 && cp <= 0x3FFFD);
}

fn isHalfWidthCodepoint(cp: u32): bool {
    return (cp >= 0x0020 && cp <= 0x007E) ||
        (cp >= 0xFF61 && cp <= 0xFFDC) ||
        (cp >= 0xFFE8 && cp <= 0xFFEE);
}

pub fn isFullWidth(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    while (i < s.len) {
        let decoded = decodeCodepoint(s, i);
        if (isFullWidthCodepoint(decoded.codepoint)) return true;
        i += if (decoded.len > 0) decoded.len else 1;
    }
    return false;
}

pub fn isHalfWidth(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    while (i < s.len) {
        let decoded = decodeCodepoint(s, i);
        if (isHalfWidthCodepoint(decoded.codepoint)) return true;
        i += if (decoded.len > 0) decoded.len else 1;
    }
    return false;
}

pub fn isVariableWidth(value: Value): bool {
    return isFullWidth(value) && isHalfWidth(value);
}

pub fn isMultibyte(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    for (c of value.str_val) {
        if (c >= 0x80) return true;
    }
    return false;
}

pub fn isSurrogatePair(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let i: usize = 0;
    while (i < s.len) {
        let decoded = decodeCodepoint(s, i);
        if (decoded.codepoint > 0xFFFF) return true;
        i += if (decoded.len > 0) decoded.len else 1;
    }
    return false;
}

pub fn isHexColor(value: Value): bool {
    if (value.kind != .String || value.str_val.len == 0) return false;
    let s = value.str_val;
    let start: usize = if (s[0] == '#') 1 else 0;
    let hex_len = s.len - start;
    if (hex_len != 3 && hex_len != 4 && hex_len != 6 && hex_len != 8) return false;
    let i = start;
    while (i < s.len) : (i += 1) {
        if (!isHexDigit(s[i])) return false;
    }
    return true;
}

fn parseRgbComponent(tok: string, allowPercent: bool): bool {
    let t = trim(tok);
    if (t.len == 0) return false;
    if (t[t.len - 1] == '%') {
        if (!allowPercent || t.len == 1) return false;
        let num_str = t[0 .. t.len - 1];
        let v = std.fmt.parseFloat(f64, num_str) catch return false;
        return v >= 0.0 && v <= 100.0;
    }
    let v = std.fmt.parseInt(i64, t, 10) catch return false;
    return v >= 0 && v <= 255;
}

fn parseAlphaComponent(tok: string): bool {
    let t = trim(tok);
    if (t.len == 0) return false;
    let v = std.fmt.parseFloat(f64, t) catch return false;
    return v >= 0.0 && v <= 1.0;
}

pub fn isRgbColor(value: Value, includePercentValues: bool): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    let is_rgba = false;
    let inner: string = "";
    if (s.len > 5 && strEq(s[0..4], "rgb(") && s[s.len - 1] == ')') {
        inner = s[4 .. s.len - 1];
    } else if (s.len > 6 && strEq(s[0..5], "rgba(") && s[s.len - 1] == ')') {
        is_rgba = true;
        inner = s[5 .. s.len - 1];
    } else {
        return false;
    }
    let parts: [4]string = ["", "", "", ""];
    let count: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= inner.len) : (i += 1) {
        if (i == inner.len || inner[i] == ',') {
            if (count >= 4) return false;
            parts[count] = inner[start..i];
            count += 1;
            start = i + 1;
        }
    }
    if (is_rgba) {
        if (count != 4) return false;
        return parseRgbComponent(parts[0], includePercentValues) &&
            parseRgbComponent(parts[1], includePercentValues) &&
            parseRgbComponent(parts[2], includePercentValues) &&
            parseAlphaComponent(parts[3]);
    }
    if (count != 3) return false;
    return parseRgbComponent(parts[0], includePercentValues) &&
        parseRgbComponent(parts[1], includePercentValues) &&
        parseRgbComponent(parts[2], includePercentValues);
}

pub fn isHSL(value: Value): bool {
    if (value.kind != .String) return false;
    let s = trim(value.str_val);
    let is_hsla = false;
    let inner: string = "";
    if (s.len > 5 && eqIgnoreCase(s[0..4], "hsl(") && s[s.len - 1] == ')') {
        inner = s[4 .. s.len - 1];
    } else if (s.len > 6 && eqIgnoreCase(s[0..5], "hsla(") && s[s.len - 1] == ')') {
        is_hsla = true;
        inner = s[5 .. s.len - 1];
    } else {
        return false;
    }
    let parts: [4]string = ["", "", "", ""];
    let count: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= inner.len) : (i += 1) {
        if (i == inner.len || inner[i] == ',') {
            if (count >= 4) return false;
            parts[count] = trim(inner[start..i]);
            count += 1;
            start = i + 1;
        }
    }
    if ((is_hsla && count != 4) || (!is_hsla && count != 3)) return false;
    let hue_s = parts[0];
    if (hue_s.len == 0) return false;
    let hue_num = hue_s;
    if (hue_s.len > 3 && eqIgnoreCase(hue_s[hue_s.len - 3 .. hue_s.len], "deg")) {
        hue_num = hue_s[0 .. hue_s.len - 3];
    }
    let hue = std.fmt.parseFloat(f64, hue_num) catch return false;
    if (std.math.isNan(hue) || std.math.isInf(hue)) return false;
    if (!parsePercentRange(parts[1])) return false;
    if (!parsePercentRange(parts[2])) return false;
    if (is_hsla && !parseAlphaComponent(parts[3])) return false;
    return true;
}

fn parsePercentRange(tok: string): bool {
    if (tok.len < 2 || tok[tok.len - 1] != '%') return false;
    let v = std.fmt.parseFloat(f64, tok[0 .. tok.len - 1]) catch return false;
    return v >= 0.0 && v <= 100.0;
}

// ===========================================================================
// Pure-CP Regex Engine for `matches`
// ===========================================================================

fn charEqFlags(a: u8, b: u8, icase: bool): bool {
    if (icase) return toLowerByte(a) == toLowerByte(b);
    return a == b;
}

fn matchClassAtom(pat: string, p_idx: usize, ch: u8, icase: bool): bool {
    if (pat[p_idx] == '.') return ch != '\n';
    if (pat[p_idx] == '\\' && p_idx + 1 < pat.len) {
        let esc = pat[p_idx + 1];
        switch (esc) {
            'd' => return isDigit(ch),
            'D' => return !isDigit(ch),
            'w' => return asciiIsAlnum(ch) || ch == '_',
            'W' => return !(asciiIsAlnum(ch) || ch == '_'),
            's' => return isSpace(ch),
            'S' => return !isSpace(ch),
            else => return charEqFlags(esc, ch, icase),
        }
    }
    if (pat[p_idx] == '[') {
        let neg = false;
        let i = p_idx + 1;
        if (i < pat.len && pat[i] == '^') {
            neg = true;
            i += 1;
        }
        let matched = false;
        while (i < pat.len && pat[i] != ']') {
            if (i + 2 < pat.len && pat[i + 1] == '-' && pat[i + 2] != ']') {
                let lo = if (icase) toLowerByte(pat[i]) else pat[i];
                let hi = if (icase) toLowerByte(pat[i + 2]) else pat[i + 2];
                let tc = if (icase) toLowerByte(ch) else ch;
                if (tc >= lo && tc <= hi) matched = true;
                i += 3;
            } else {
                if (charEqFlags(pat[i], ch, icase)) matched = true;
                i += 1;
            }
        }
        return if (neg) !matched else matched;
    }
    return charEqFlags(pat[p_idx], ch, icase);
}

fn atomStepLen(pat: string, p_idx: usize): usize {
    if (pat[p_idx] == '\\' && p_idx + 1 < pat.len) return 2;
    if (pat[p_idx] == '[') {
        let i = p_idx + 1;
        while (i < pat.len && pat[i] != ']') : (i += 1) {}
        return if (i < pat.len) (i - p_idx + 1) else 1;
    }
    return 1;
}

fn matchHere(pat: string, p_idx: usize, text: string, t_idx: usize, icase: bool): bool {
    if (p_idx >= pat.len) return true;
    if (pat[p_idx] == '$' && p_idx + 1 == pat.len) {
        return t_idx == text.len;
    }
    let alen = atomStepLen(pat, p_idx);
    let q_idx = p_idx + alen;
    if (q_idx < pat.len) {
        let q = pat[q_idx];
        if (q == '*') {
            let cur = t_idx;
            while (true) {
                if (matchHere(pat, q_idx + 1, text, cur, icase)) return true;
                if (cur >= text.len || !matchClassAtom(pat, p_idx, text[cur], icase)) break;
                cur += 1;
            }
            return false;
        }
        if (q == '+') {
            if (t_idx >= text.len || !matchClassAtom(pat, p_idx, text[t_idx], icase)) return false;
            let cur = t_idx + 1;
            while (true) {
                if (matchHere(pat, q_idx + 1, text, cur, icase)) return true;
                if (cur >= text.len || !matchClassAtom(pat, p_idx, text[cur], icase)) break;
                cur += 1;
            }
            return false;
        }
        if (q == '?') {
            if (t_idx < text.len && matchClassAtom(pat, p_idx, text[t_idx], icase)) {
                if (matchHere(pat, q_idx + 1, text, t_idx + 1, icase)) return true;
            }
            return matchHere(pat, q_idx + 1, text, t_idx, icase);
        }
    }
    if (t_idx < text.len && matchClassAtom(pat, p_idx, text[t_idx], icase)) {
        return matchHere(pat, p_idx + alen, text, t_idx + 1, icase);
    }
    return false;
}

fn matchBranch(pat: string, text: string, icase: bool): bool {
    if (pat.len > 0 && pat[0] == '^') {
        return matchHere(pat, 1, text, 0, icase);
    }
    let start: usize = 0;
    while (start <= text.len) : (start += 1) {
        if (matchHere(pat, 0, text, start, icase)) return true;
    }
    return false;
}

pub fn matches(value: Value, pattern: string, modifiers: string): bool {
    if (value.kind != .String) return false;
    let icase = std.mem.indexOfScalar(u8, modifiers, 'i') != null;
    let text = value.str_val;
    let start: usize = 0;
    let i: usize = 0;
    let in_bracket = false;
    while (i <= pattern.len) : (i += 1) {
        if (i < pattern.len) {
            if (pattern[i] == '[' && (i == 0 || pattern[i - 1] != '\\')) in_bracket = true;
            if (pattern[i] == ']' && in_bracket) in_bracket = false;
        }
        if (i == pattern.len || (!in_bracket && pattern[i] == '|')) {
            if (matchBranch(pattern[start..i], text, icase)) return true;
            start = i + 1;
        }
    }
    return false;
}

// ===========================================================================
// Decorator Registrars (String Part 1)
// ===========================================================================

fn containsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isString() && contains(v, args.constraints[0].str_val); }
pub fn Contains(allocator: std.mem.Allocator, target: string, property: string, seed: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(seed); try registerRule(allocator, target, property, CONTAINS, containsVal, "$property must contain a $constraint1 string", cs, opts); }
fn notContainsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isString() && notContains(v, args.constraints[0].str_val); }
pub fn NotContains(allocator: std.mem.Allocator, target: string, property: string, seed: string, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(seed); try registerRule(allocator, target, property, NOT_CONTAINS, notContainsVal, "$property should not contain a $constraint1 string", cs, opts); }
fn isAlphaVal(v: Value, args: ValidationArguments): bool { * = args; return isAlpha(v); }
pub fn IsAlpha(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ALPHA, isAlphaVal, "$property must contain only letters (a-zA-Z)", [], opts); }
fn isAlnumVal(v: Value, args: ValidationArguments): bool { * = args; return isAlphanumeric(v); }
pub fn IsAlphanumeric(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ALPHANUMERIC, isAlnumVal, "$property must contain only letters and numbers", [], opts); }
fn isAsciiVal(v: Value, args: ValidationArguments): bool { * = args; return isAscii(v); }
pub fn IsAscii(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_ASCII, isAsciiVal, "$property must contain only ASCII characters", [], opts); }
fn isBase32Val(v: Value, args: ValidationArguments): bool { return isBase32(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsBase32(allocator: std.mem.Allocator, target: string, property: string, crockford: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(crockford); try registerRule(allocator, target, property, IS_BASE32, isBase32Val, "$property must be base32 encoded", cs, opts); }
fn isBase58Val(v: Value, args: ValidationArguments): bool { * = args; return isBase58(v); }
pub fn IsBase58(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_BASE58, isBase58Val, "$property must be base58 encoded", [], opts); }
fn isBase64Val(v: Value, args: ValidationArguments): bool { return isBase64(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsBase64(allocator: std.mem.Allocator, target: string, property: string, urlSafe: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(urlSafe); try registerRule(allocator, target, property, IS_BASE64, isBase64Val, "$property must be base64 encoded", cs, opts); }
fn isBoolStrVal(v: Value, args: ValidationArguments): bool { * = args; return isBooleanString(v); }
pub fn IsBooleanString(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_BOOLEAN_STRING, isBoolStrVal, "$property must be a boolean string", [], opts); }
fn isNumStrVal(v: Value, args: ValidationArguments): bool { return isNumberString(v, args.constraints.len > 0 && args.constraints[0].bool_val); }
pub fn IsNumberString(allocator: std.mem.Allocator, target: string, property: string, noSymbols: bool, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(noSymbols); try registerRule(allocator, target, property, IS_NUMBER_STRING, isNumStrVal, "$property must be a number string", cs, opts); }
fn isDecimalVal(v: Value, args: ValidationArguments): bool { return isDecimal(v, IsDecimalOptions{ force_decimal: args.constraints.len > 0 && args.constraints[0].bool_val }); }
pub fn IsDecimal(allocator: std.mem.Allocator, target: string, property: string, decOpts: IsDecimalOptions, opts: ValidationOptions)! { let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(decOpts.force_decimal); try registerRule(allocator, target, property, IS_DECIMAL, isDecimalVal, "$property is not a valid decimal number.", cs, opts); }
fn isOctalVal(v: Value, args: ValidationArguments): bool { * = args; return isOctal(v); }
pub fn IsOctal(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_OCTAL, isOctalVal, "$property must be valid octal number", [], opts); }
fn isHexVal(v: Value, args: ValidationArguments): bool { * = args; return isHexadecimal(v); }
pub fn IsHexadecimal(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! { try registerRule(allocator, target, property, IS_HEXADECIMAL, isHexVal, "$property must be a hexadecimal number", [], opts); }

fn isByteLenVal(v: Value, args: ValidationArguments): bool {
    let mn: usize = if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0;
    let mx: usize? = if (args.constraints.len > 1 && args.constraints[1].isNumber()) @intFromFloat(args.constraints[1].num_val) else null;
    return isByteLength(v, mn, mx);
}
pub fn IsByteLength(allocator: std.mem.Allocator, target: string, property: string, minB: usize, maxB: usize?, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 2) };
    cs[0] = Value.fromInt(@intCast(minB));
    cs[1] = if (mx := maxB) Value.fromInt(@intCast(mx)) else Value.undef();
    try registerRule(allocator, target, property, IS_BYTE_LENGTH, isByteLenVal, "$property's byte length must fall into ($constraint1, $constraint2) range", cs, opts);
}

fn lengthVal(v: Value, args: ValidationArguments): bool {
    let mn: usize = if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0;
    let mx: usize? = if (args.constraints.len > 1 && args.constraints[1].isNumber()) @intFromFloat(args.constraints[1].num_val) else null;
    return length(v, mn, mx);
}
pub fn Length(allocator: std.mem.Allocator, target: string, property: string, minL: usize, maxL: usize?, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 2) };
    cs[0] = Value.fromInt(@intCast(minL));
    cs[1] = if (mx := maxL) Value.fromInt(@intCast(mx)) else Value.undef();
    try registerRule(allocator, target, property, LENGTH, lengthVal, "$property must be longer than or equal to $constraint1 and shorter than or equal to $constraint2 characters", cs, opts);
}

fn minLenVal(v: Value, args: ValidationArguments): bool { return minLength(v, if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0); }
pub fn MinLength(allocator: std.mem.Allocator, target: string, property: string, minL: usize, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(minL));
    try registerRule(allocator, target, property, MIN_LENGTH, minLenVal, "$property must be longer than or equal to $constraint1 characters", cs, opts);
}

fn maxLenVal(v: Value, args: ValidationArguments): bool { return maxLength(v, if (args.constraints.len > 0 && args.constraints[0].isNumber()) @intFromFloat(args.constraints[0].num_val) else 0); }
pub fn MaxLength(allocator: std.mem.Allocator, target: string, property: string, maxL: usize, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(maxL));
    try registerRule(allocator, target, property, MAX_LENGTH, maxLenVal, "$property must be shorter than or equal to $constraint1 characters", cs, opts);
}

fn isLowerVal(v: Value, args: ValidationArguments): bool { * = args; return isLowercase(v); }
pub fn IsLowercase(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_LOWERCASE, isLowerVal, "$property must be a lowercase string", [], opts);
}

fn isUpperVal(v: Value, args: ValidationArguments): bool { * = args; return isUppercase(v); }
pub fn IsUppercase(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_UPPERCASE, isUpperVal, "$property must be uppercase", [], opts);
}

fn isFullWidthVal(v: Value, args: ValidationArguments): bool { * = args; return isFullWidth(v); }
pub fn IsFullWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_FULL_WIDTH, isFullWidthVal, "$property must contain a full-width characters", [], opts);
}

fn isHalfWidthVal(v: Value, args: ValidationArguments): bool { * = args; return isHalfWidth(v); }
pub fn IsHalfWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_HALF_WIDTH, isHalfWidthVal, "$property must contain a half-width characters", [], opts);
}

fn isVarWidthVal(v: Value, args: ValidationArguments): bool { * = args; return isVariableWidth(v); }
pub fn IsVariableWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_VARIABLE_WIDTH, isVarWidthVal, "$property must contain a full-width and half-width characters", [], opts);
}

fn isMultibyteVal(v: Value, args: ValidationArguments): bool { * = args; return isMultibyte(v); }
pub fn IsMultibyte(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_MULTIBYTE, isMultibyteVal, "$property must contain one or more multibyte chars", [], opts);
}

fn isSurrogateVal(v: Value, args: ValidationArguments): bool { * = args; return isSurrogatePair(v); }
pub fn IsSurrogatePair(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_SURROGATE_PAIR, isSurrogateVal, "$property must contain any surrogate pairs chars", [], opts);
}

fn isHexColorVal(v: Value, args: ValidationArguments): bool { * = args; return isHexColor(v); }
pub fn IsHexColor(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_HEX_COLOR, isHexColorVal, "$property must be a hexadecimal color", [], opts);
}

fn isRgbVal(v: Value, args: ValidationArguments): bool { return isRgbColor(v, if (args.constraints.len > 0) args.constraints[0].bool_val else true); }
pub fn IsRgbColor(allocator: std.mem.Allocator, target: string, property: string, includePercent: bool, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(includePercent);
    try registerRule(allocator, target, property, IS_RGB_COLOR, isRgbVal, "$property must be RGB color", cs, opts);
}

fn isHslVal(v: Value, args: ValidationArguments): bool { * = args; return isHSL(v); }
pub fn IsHSL(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_HSL, isHslVal, "$property must be a HSL color", [], opts);
}

fn matchesVal(v: Value, args: ValidationArguments): bool {
    if (args.constraints.len == 0 || !args.constraints[0].isString()) return false;
    let mods = if (args.constraints.len > 1 && args.constraints[1].isString()) args.constraints[1].str_val else "";
    return matches(v, args.constraints[0].str_val, mods);
}
pub fn Matches(allocator: std.mem.Allocator, target: string, property: string, pattern: string, modifiers: string, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 2) };
    cs[0] = Value.fromString(pattern);
    cs[1] = Value.fromString(modifiers);
    try registerRule(allocator, target, property, MATCHES, matchesVal, "$property must match $constraint1 regular expression", cs, opts);
}
