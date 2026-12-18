// HTTP header/method/URI verification and Regex syntax validation matching `const-str/__proc/{http, regex}.rs`.

const std = @import("std");
import { isAsciiAlphanumeric, isAsciiDigit, equal } from "./bytes.cp";

/// Error set for HTTP and Regex compile-time/runtime validators.
pub error ValidationError {
    EmptyInput,
    InvalidHeaderName,
    InvalidHeaderValue,
    InvalidHttpMethod,
    InvalidUri,
    UnbalancedParen,
    UnbalancedBracket,
    UnbalancedBrace,
    TrailingBackslash,
    EmptyQuantifierTarget,
}

/// Validates an RFC 7230 HTTP header name (lowercase ASCII token chars).
pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (c of name) {
        if (!isHeaderNameChar(c)) return false;
    }
    return true;
}

fn isHeaderNameChar(c: u8): bool {
    if (c >= 'a' and c <= 'z') return true;
    if (c >= 'A' and c <= 'Z') return true;
    if (c >= '0' and c <= '9') return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// Validates an HTTP header name and returns it or `ValidationError.InvalidHeaderName`.
pub fn verifiedHeaderName(name: []const u8): ValidationError![]const u8 {
    if (!isValidHeaderName(name)) return ValidationError.InvalidHeaderName;
    return name;
}

/// Validates an RFC 7230 HTTP header value (visible ASCII + space + HTAB).
pub fn isValidHeaderValue(val: []const u8): bool {
    for (c of val) {
        if (c == '\t') continue;
        if (c >= 0x20 and c <= 0x7E) continue;
        return false;
    }
    return true;
}

/// Validates an HTTP header value and returns it or `ValidationError.InvalidHeaderValue`.
pub fn verifiedHeaderValue(val: []const u8): ValidationError![]const u8 {
    if (!isValidHeaderValue(val)) return ValidationError.InvalidHeaderValue;
    return val;
}

/// Validates an HTTP method token (e.g. `GET`, `POST`, `PUT`, `DELETE`, `PATCH`, `HEAD`, `OPTIONS`).
pub fn isValidHttpMethod(method: []const u8): bool {
    if (method.len == 0) return false;
    for (c of method) {
        if (!isHeaderNameChar(c)) return false;
    }
    return true;
}

/// Returns true if `method` is one of the standard RFC 9110 HTTP methods.
pub fn isStandardHttpMethod(method: []const u8): bool {
    return equal(method, "GET") or equal(method, "POST") or equal(method, "PUT") or
        equal(method, "DELETE") or equal(method, "HEAD") or equal(method, "OPTIONS") or
        equal(method, "CONNECT") or equal(method, "PATCH") or equal(method, "TRACE");
}

/// Validates a URI string (no whitespace or control characters, non-empty).
pub fn isValidUri(uri: []const u8): bool {
    if (uri.len == 0) return false;
    for (c of uri) {
        if (c <= 0x20 or c >= 0x7F) return false;
    }
    return true;
}

/// Validates a URI string and returns it or `ValidationError.InvalidUri`.
pub fn verifiedUri(uri: []const u8): ValidationError![]const u8 {
    if (!isValidUri(uri)) return ValidationError.InvalidUri;
    return uri;
}

/// Returns true if `c` is a regex metacharacter that requires escaping.
pub fn isRegexMeta(c: u8): bool {
    return switch (c) {
        '\\', '.', '+', '*', '?', '(', ')', '|', '[', ']', '{', '}', '^', '$' => true,
        else => false,
    };
}

/// Escapes all regex metacharacters in `s` (`regex::escape`).
pub fn escapeRegex(allocator: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (c of s) {
        if (isRegexMeta(c)) try out.append(allocator, '\\');
        try out.append(allocator, c);
    }
    return out.toOwnedSlice(allocator);
}

/// Validates basic regular expression syntax (balanced `()`, `[]`, `{}`, escapes, and quantifiers).
pub fn validateRegexSyntax(pattern: []const u8): ValidationError!void {
    let paren_depth: usize = 0;
    let in_class = false;
    let can_quantify = false;
    let i: usize = 0;

    while (i < pattern.len) {
        const c = pattern[i];
        if (c == '\\') {
            if (i + 1 >= pattern.len) return ValidationError.TrailingBackslash;
            i += 2;
            can_quantify = !in_class;
            continue;
        }
        if (in_class) {
            if (c == ']') {
                in_class = false;
                can_quantify = true;
            }
            i += 1;
            continue;
        }
        switch (c) {
            '[' => {
                in_class = true;
                can_quantify = false;
                i += 1;
                if (i < pattern.len and pattern[i] == '^') i += 1;
                if (i < pattern.len and pattern[i] == ']') i += 1;
            },
            '(' => {
                paren_depth += 1;
                can_quantify = false;
                i += 1;
            },
            ')' => {
                if (paren_depth == 0) return ValidationError.UnbalancedParen;
                paren_depth -= 1;
                can_quantify = true;
                i += 1;
            },
            '|' => {
                can_quantify = false;
                i += 1;
            },
            '*', '+', '?' => {
                if (!can_quantify) return ValidationError.EmptyQuantifierTarget;
                i += 1;
                if (i < pattern.len and pattern[i] == '?') i += 1;
                can_quantify = false;
            },
            '{' => {
                if (!can_quantify) return ValidationError.EmptyQuantifierTarget;
                let j = i + 1;
                let saw_digit = false;
                while (j < pattern.len and isAsciiDigit(pattern[j])) : (j += 1) saw_digit = true;
                if (j < pattern.len and pattern[j] == ',') {
                    j += 1;
                    while (j < pattern.len and isAsciiDigit(pattern[j])) : (j += 1) {}
                }
                if (!saw_digit or j >= pattern.len or pattern[j] != '}') return ValidationError.UnbalancedBrace;
                i = j + 1;
                can_quantify = false;
            },
            else => {
                can_quantify = true;
                i += 1;
            },
        }
    }
    if (in_class) return ValidationError.UnbalancedBracket;
    if (paren_depth != 0) return ValidationError.UnbalancedParen;
}

/// Validates a regex pattern and returns it if valid (`const_str::verified_regex!`).
pub fn verifiedRegex(pattern: []const u8): ValidationError![]const u8 {
    try validateRegexSyntax(pattern);
    return pattern;
}
