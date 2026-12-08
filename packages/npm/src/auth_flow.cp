// Authentication flows, WebAuthn/OTP challenges, CIDR allowlist validation, and .npmrc credential writers.
// Ported from npm@12.2.3 (lib/utils/auth.js, lib/utils/read-user-info.js, lib/commands/login.js, lib/commands/token.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    trimAscii,
    isAsciiDigit,
    eqlIgnoreCase,
} from "./types.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub enum AuthFlowType {
    web,
    legacy,
}

pub fn parseAuthFlowType(s: []const u8): AuthFlowType {
    if (eqlIgnoreCase(s, "legacy")) return .legacy;
    return .web;
}

pub enum TwoFactorMode {
    disabled,
    auth_only,
    auth_and_writes,
}

pub fn twoFactorModeName(m: TwoFactorMode): []const u8 {
    return switch (m) {
        .disabled => "disabled",
        .auth_only => "auth-only",
        .auth_and_writes => "auth-and-writes",
    };
}

pub fn parseTwoFactorMode(s: []const u8): TwoFactorMode? {
    if (std.mem.eql(u8, s, "auth-only")) return .auth_only;
    if (std.mem.eql(u8, s, "auth-and-writes")) return .auth_and_writes;
    if (std.mem.eql(u8, s, "disabled") or std.mem.eql(u8, s, "none")) return .disabled;
    return null;
}

/// Validates a 6-digit TOTP one-time password (`--otp=123456`).
pub fn isValidOtpCode(otp: []const u8): bool {
    const s = trimAscii(otp);
    if (s.len != 6 and s.len != 8) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) return false;
        i += 1;
    }
    return true;
}

/// Validates a registry username (non-empty, lowercase, URL-safe, no leading dot).
pub fn isValidRegistryUsername(user: []const u8): bool {
    if (user.len == 0 or user.len > 64) return false;
    if (user[0] == '.' or user[0] == '-') return false;
    let i: usize = 0;
    while (i < user.len) {
        const c = user[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= '0' and c <= '9') or c == '-' or c == '_' or c == '.';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Validates a basic email address for `npm adduser` / `npm profile set email`.
pub fn isValidEmail(email: []const u8): bool {
    const s = trimAscii(email);
    if (s.len < 5) return false;
    const at = std.mem.indexOfScalar(u8, s, '@') orelse return false;
    if (at == 0 or at + 3 >= s.len) return false;
    const domain = s[at + 1 ..];
    const dot = std.mem.indexOfScalar(u8, domain, '.') orelse return false;
    if (dot == 0 or dot + 1 >= domain.len) return false;
    if (std.mem.indexOfScalar(u8, s, ' ') != null) return false;
    return true;
}

// ============================================================================
// IPv4 / IPv6 CIDR Validation (for `npm token create --cidr=...`)
// ============================================================================

pub struct CidrInfo {
    pub is_ipv6: bool = false,
    pub prefix_len: u8 = 0,
    pub valid: bool = false,
}

/// Parses and validates an IPv4 (e.g. `192.168.1.0/24`) or IPv6 (e.g. `2001:db8::/32`) CIDR block.
pub fn parseCidrBlock(raw: []const u8): CidrInfo {
    const s = trimAscii(raw);
    let out = CidrInfo{};
    const slash = std.mem.indexOfScalar(u8, s, '/') orelse return out;
    const addr = s[0..slash];
    const pfx_str = s[slash + 1 ..];
    if (addr.len == 0 or pfx_str.len == 0 or pfx_str.len > 3) return out;

    let pfx: u16 = 0;
    let i: usize = 0;
    while (i < pfx_str.len) {
        if (!isAsciiDigit(pfx_str[i])) return out;
        pfx = pfx * 10 + @as(u16, pfx_str[i] - '0');
        i += 1;
    }

    if (std.mem.indexOfScalar(u8, addr, ':') != null) {
        // IPv6 check
        if (pfx > 128) return out;
        let k: usize = 0;
        while (k < addr.len) {
            const c = addr[k];
            const ok = isAsciiDigit(c) or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F') or c == ':';
            if (!ok) return out;
            k += 1;
        }
        out.is_ipv6 = true;
        out.prefix_len = @intCast(pfx);
        out.valid = true;
        return out;
    }

    // IPv4 check: 4 dot-separated octets in 0..255
    if (pfx > 32) return out;
    let octets: usize = 0;
    let start: usize = 0;
    while (start <= addr.len) {
        let end = start;
        while (end < addr.len and addr[end] != '.') end += 1;
        const part = addr[start..end];
        if (part.len == 0 or part.len > 3) return out;
        let val: u16 = 0;
        let m: usize = 0;
        while (m < part.len) {
            if (!isAsciiDigit(part[m])) return out;
            val = val * 10 + @as(u16, part[m] - '0');
            m += 1;
        }
        if (val > 255) return out;
        octets += 1;
        if (end == addr.len) break;
        start = end + 1;
    }
    if (octets != 4) return out;
    out.is_ipv6 = false;
    out.prefix_len = @intCast(pfx);
    out.valid = true;
    return out;
}

/// Validates a comma-separated CIDR allowlist string.
pub fn validateCidrList(list_str: []const u8): bool {
    const s = trimAscii(list_str);
    if (s.len == 0) return true;
    let start: usize = 0;
    while (start <= s.len) {
        let end = start;
        while (end < s.len and s[end] != ',') end += 1;
        const item = trimAscii(s[start..end]);
        if (item.len == 0 or !parseCidrBlock(item).valid) return false;
        if (end == s.len) break;
        start = end + 1;
    }
    return true;
}

// ============================================================================
// .npmrc Registry Auth Line Formatter & CouchDB Payload Builder
// ============================================================================

/// Formats the registry-scoped `.npmrc` credential line: `//registry.npmjs.org/:_authToken=<token>`.
pub fn formatNpmrcAuthTokenLine(registry_url: []const u8, token: []const u8, out: *LongStr) {
    out.clear();
    let stripped = trimAscii(registry_url);
    if (std.mem.startsWith(u8, stripped, "https:")) stripped = stripped[6..]
    else if (std.mem.startsWith(u8, stripped, "http:")) stripped = stripped[5..];
    out.append(stripped);
    if (!std.mem.endsWith(u8, out.slice(), "/")) out.appendByte('/');
    out.append(":_authToken=");
    out.append(token);
}

/// Builds the CouchDB user registration/login JSON body (`/-/user/org.couchdb.user:<name>`).
pub fn buildCouchDbUserJson(username: []const u8, password: []const u8, email: []const u8, out: *HugeStr) {
    out.clear();
    out.append("{\"_id\":\"org.couchdb.user:");
    jsonEscapeAppend(username, out);
    out.append("\",\"name\":\"");
    jsonEscapeAppend(username, out);
    out.append("\",\"password\":\"");
    jsonEscapeAppend(password, out);
    out.append("\",\"type\":\"user\",\"roles\":[]");
    if (email.len > 0) {
        out.append(",\"email\":\"");
        jsonEscapeAppend(email, out);
        out.appendByte('"');
    }
    out.appendByte('}');
}

/// Strips authentication lines for a given registry from an `.npmrc` document (used by `npm logout`).
pub fn stripRegistryAuthLines(npmrc_text: []const u8, registry_url: []const u8, out: *HugeStr): usize {
    out.clear();
    let stripped = trimAscii(registry_url);
    if (std.mem.startsWith(u8, stripped, "https:")) stripped = stripped[6..]
    else if (std.mem.startsWith(u8, stripped, "http:")) stripped = stripped[5..];
    const host_prefix = std.mem.trimEnd(u8, stripped, "/");

    let removed: usize = 0;
    let start: usize = 0;
    while (start < npmrc_text.len) {
        let end = start;
        while (end < npmrc_text.len and npmrc_text[end] != '\n') end += 1;
        const line = npmrc_text[start..end];
        const is_match = host_prefix.len > 0 and std.mem.startsWith(u8, trimAscii(line), host_prefix) and
            (std.mem.indexOf(u8, line, ":_authToken=") != null or std.mem.indexOf(u8, line, ":_auth=") != null);
        if (is_match) {
            removed += 1;
        } else {
            if (!out.isEmpty()) out.appendByte('\n');
            out.append(line);
        }
        start = if (end < npmrc_text.len) end + 1 else npmrc_text.len;
    }
    return removed;
}
