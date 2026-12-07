// Source: npm/is-url@1.2.4 (https://github.com/segmentio/is-url, MIT) | Upstream LOC: 47 -> CP LOC: 130 (276.6%)

const std = @import("std");

/// Check if an ASCII byte is a regex `\w` word character (`[A-Za-z0-9_]`).
fn isWordByte(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_';
}

/// Check if a byte is ASCII whitespace (`\s`: space, tab, LF, VT, FF, CR).
fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == 0x0b || c == 0x0c || c == '\r';
}

/// Check if a byte matches `[\:?\d]` (`:`, `?`, or `0-9`).
fn isLocalhostPortOrQueryChar(c: u8): bool {
    return c == ':' || c == '?' || (c >= '0' && c <= '9');
}

/// Match `protocolAndDomainRE = /^(?:\w+:)?\/\/(\S+)$/` and return capture group 1
/// (`everythingAfterProtocol`), or `null` if the string does not match.
pub fn extractAfterProtocol(input: []const u8): ([]const u8)? {
    let idx: usize = 0;

    // Optional `(?:\w+:)?`
    if (input.len >= 2 && !(input[0] == '/' && input[1] == '/')) {
        let start = idx;
        while (idx < input.len && isWordByte(input[idx])) {
            idx += 1;
        }
        if (idx == start || idx >= input.len || input[idx] != ':') {
            return null;
        }
        idx += 1; // consume ':'
    }

    // Required `\/\/`
    if (idx + 2 > input.len || input[idx] != '/' || input[idx + 1] != '/') {
        return null;
    }
    idx += 2;

    // Required `(\S+)$` (at least one non-whitespace byte, and no whitespace until end)
    if (idx >= input.len) {
        return null;
    }
    let rest = input[idx..];
    for (b of rest) {
        if (isAsciiWhitespace(b)) {
            return null;
        }
    }
    return rest;
}

/// Match `localhostDomainRE = /^localhost[\:?\d]*(?:[^\:?\d]\S*)?$/`.
pub fn isLocalhostDomain(s: []const u8): bool {
    const prefix = "localhost";
    if (!std.mem.startsWith(u8, s, prefix)) {
        return false;
    }
    let idx: usize = prefix.len;
    while (idx < s.len && isLocalhostPortOrQueryChar(s[idx])) {
        idx += 1;
    }
    if (idx == s.len) {
        return true;
    }
    // Optional `(?:[^\:?\d]\S*)?`
    if (isLocalhostPortOrQueryChar(s[idx])) {
        return false;
    }
    idx += 1;
    while (idx < s.len) {
        if (isAsciiWhitespace(s[idx])) {
            return false;
        }
        idx += 1;
    }
    return true;
}

/// Match `nonLocalhostDomainRE = /^[^\s\.]+\.\S{2,}$/`.
pub fn isNonLocalhostDomain(s: []const u8): bool {
    let idx: usize = 0;
    while (idx < s.len && !isAsciiWhitespace(s[idx]) && s[idx] != '.') {
        idx += 1;
    }
    // Must have at least 1 char before '.', then '.', then at least 2 non-whitespace chars
    if (idx == 0 || idx >= s.len || s[idx] != '.') {
        return false;
    }
    idx += 1; // consume '.'
    let after_dot = s.len - idx;
    if (after_dot < 2) {
        return false;
    }
    while (idx < s.len) {
        if (isAsciiWhitespace(s[idx])) {
            return false;
        }
        idx += 1;
    }
    return true;
}

/// Loosely validate a URL `string`.
/// Uses two levels of matching (protocol/domain split, then localhost or non-localhost domain)
/// matching `is-url@1.2.4` without regex backtracking (ReDoS-free).
pub fn isUrl(input: []const u8): bool {
    const everything_after_protocol = extractAfterProtocol(input) orelse return false;
    if (everything_after_protocol.len == 0) {
        return false;
    }
    if (isLocalhostDomain(everything_after_protocol) ||
        isNonLocalhostDomain(everything_after_protocol))
    {
        return true;
    }
    return false;
}

/// Optional-string variant of `isUrl` (mirrors `typeof string !== 'string' => false`).
pub fn isUrlOpt(input: ([]const u8)?): bool {
    const s = input orelse return false;
    return isUrl(s);
}
