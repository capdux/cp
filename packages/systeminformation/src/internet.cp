// Internet connectivity checks, URL parsing, HTTP status, and ping latency parsers.
// Ported from systeminformation/lib/internet.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
    toU16,
    toU32,
    toFloat,
    roundTo,
    sanitizeShellString,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct InetChecksiteData {
    pub url: MedStr = MedStr.empty(),
    pub ok: bool = false,
    pub status: u16 = 0,
    pub ms: f64 = -1.0,
}

pub struct ParsedUrl {
    pub valid: bool = false,
    pub scheme: SmallStr = SmallStr.empty(),
    pub host: SmallStr = SmallStr.empty(),
    pub port: u16 = 80,
    pub path: MedStr = MedStr.empty(),
}

// ============================================================================
// URL, HTTP Status & Ping RTT Parsers
// ============================================================================

/// Parses an HTTP/HTTPS URL into scheme, host, port, and path components.
pub fn parseUrl(raw_url: []const u8): ParsedUrl {
    let out = ParsedUrl{};
    let s = trimSpaces(raw_url);
    if (s.len == 0) return out;

    if (startsWithIgnoreCase(s, "https://")) {
        out.scheme.set("https");
        out.port = 443;
        s = s[8..];
    } else if (startsWithIgnoreCase(s, "http://")) {
        out.scheme.set("http");
        out.port = 80;
        s = s[7..];
    } else {
        out.scheme.set("http");
        out.port = 80;
    }

    const slash_idx = std.mem.indexOfScalar(u8, s, '/');
    const authority = if (idx := slash_idx) s[0..idx] else s;
    const path_part = if (idx := slash_idx) s[idx..] else "/";

    if (authority.len == 0) return out;

    if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
        out.host.set(authority[0..colon]);
        const p = toU16(authority[colon + 1 ..], out.port);
        if (p > 0) out.port = p;
    } else {
        out.host.set(authority);
    }
    out.path.set(path_part);
    out.valid = !out.host.isEmpty();
    return out;
}

/// Extracts the 3-digit HTTP status code from an HTTP/1.x or HTTP/2 response status line.
pub fn parseHttpStatusCode(status_line: []const u8): u16 {
    const line = trimSpaces(status_line);
    if (!startsWithIgnoreCase(line, "HTTP/")) return 0;
    const sp = std.mem.indexOfScalar(u8, line, ' ') orelse return 0;
    const code = toU32(trimSpaces(line[sp + 1 ..]), 0);
    if (code >= 100 and code <= 599) return @intCast(code);
    return 0;
}

/// Parses RTT latency (ms) from Linux/macOS/Windows `ping` output (e.g. `time=14.2 ms` or `time<1ms`).
pub fn parsePingLatencyMs(ping_output: []const u8): f64 {
    let it = std.mem.splitScalar(u8, ping_output, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (idx := std.mem.indexOf(u8, line, "time=")) {
            const val = toFloat(line[idx + 5 ..], -1.0);
            if (val >= 0.0) return roundTo(val, 2);
        }
        if (std.mem.indexOf(u8, line, "time<1ms") != null) {
            return 0.5;
        }
        if (idx2 := std.mem.indexOf(u8, line, "Average = ")) {
            const val = toFloat(line[idx2 + 10 ..], -1.0);
            if (val >= 0.0) return roundTo(val, 2);
        }
    }
    return -1.0;
}

/// Builds a sanitized `InetChecksiteData` result from an HTTP response status line and elapsed ms.
pub fn evaluateChecksite(url: []const u8, status_line: []const u8, elapsed_ms: f64): InetChecksiteData {
    let out = InetChecksiteData{};
    out.url.set(url);
    out.status = parseHttpStatusCode(status_line);
    out.ok = out.status >= 200 and out.status < 400;
    out.ms = if (elapsed_ms >= 0.0) roundTo(elapsed_ms, 2) else -1.0;
    return out;
}

/// Sanitizes a target hostname for safe ping/latency invocation (defaults to `8.8.8.8`).
pub fn sanitizePingHost(host: []const u8, out: []u8): []const u8 {
    const clean = sanitizeShellString(trimSpaces(host), true, out);
    if (clean.len == 0) {
        const def = "8.8.8.8";
        if (out.len >= def.len) {
            @memcpy(out[0..def.len], def);
            return out[0..def.len];
        }
        return "";
    }
    return clean;
}
