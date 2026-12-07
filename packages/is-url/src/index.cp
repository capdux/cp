// Source: npm/is-url@1.2.4 (https://github.com/segmentio/is-url, MIT) | Upstream LOC: 47 -> CP LOC: 56 (119.1%)

const std = @import("std");

fn isWordByte(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == 0x0b || c == 0x0c || c == '\r';
}

fn isPortOrQuery(c: u8): bool { return c == ':' || c == '?' || (c >= '0' && c <= '9'); }

/// Match `protocolAndDomainRE = /^(?:\w+:)?\/\/(\S+)$/` and return capture group 1.
pub fn extractAfterProtocol(input: []const u8): ([]const u8)? {
    let idx: usize = 0;
    if (input.len >= 2 && !(input[0] == '/' && input[1] == '/')) {
        while (idx < input.len && isWordByte(input[idx])) { idx += 1; }
        if (idx == 0 || idx >= input.len || input[idx] != ':') { return null; }
        idx += 1;
    }
    if (idx + 2 > input.len || input[idx] != '/' || input[idx + 1] != '/') { return null; }
    idx += 2;
    if (idx >= input.len) { return null; }
    const rest = input[idx..];
    for (b of rest) { if (isAsciiWhitespace(b)) { return null; } }
    return rest;
}

/// Match `localhostDomainRE = /^localhost[\:?\d]*(?:[^\:?\d]\S*)?$/`.
pub fn isLocalhostDomain(s: []const u8): bool {
    if (!std.mem.startsWith(u8, s, "localhost")) { return false; }
    let idx: usize = 9;
    while (idx < s.len && isPortOrQuery(s[idx])) { idx += 1; }
    while (idx < s.len) { if (isAsciiWhitespace(s[idx])) { return false; } idx += 1; }
    return true;
}

/// Match `nonLocalhostDomainRE = /^[^\s\.]+\.\S{2,}$/`.
pub fn isNonLocalhostDomain(s: []const u8): bool {
    let idx: usize = 0;
    while (idx < s.len && !isAsciiWhitespace(s[idx]) && s[idx] != '.') { idx += 1; }
    if (idx == 0 || idx + 3 > s.len || s[idx] != '.') { return false; }
    idx += 1;
    while (idx < s.len) { if (isAsciiWhitespace(s[idx])) { return false; } idx += 1; }
    return true;
}

/// Loosely validate a URL string (ReDoS-free port of `is-url@1.2.4`).
pub fn isUrl(input: []const u8): bool {
    const rest = extractAfterProtocol(input) orelse return false;
    return rest.len > 0 && (isLocalhostDomain(rest) || isNonLocalhostDomain(rest));
}

pub fn isUrlOpt(input: ([]const u8)?): bool { return isUrl(input orelse return false); }
