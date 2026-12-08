// URL parsing, proxy configuration, header normalization, and utility helpers for needle.
import { eqIgnoreCase, isDigit, trim } from "cap:ascii";
const std = @import("std");

pub struct ParsedUrl {
    scheme: []const u8 = "http",
    username: ([]const u8)? = null,
    password: ([]const u8)? = null,
    host: []const u8 = "",
    port: u16? = null,
    path: []const u8 = "/",
    query: ([]const u8)? = null,
    hash: ([]const u8)? = null,

    pub fn effectivePort(): u16 {
        if (p := _.port) return p;
        if (eqIgnoreCase(_.scheme, "https")) return 443;
        return 80;
    }

    pub fn isSecure(): bool {
        return eqIgnoreCase(_.scheme, "https");
    }
}

/// Parse an HTTP/HTTPS URL into scheme, userinfo, host, port, path, query, and hash slices.
pub fn parseHttpUrl(raw_url: []const u8): ParsedUrl {
    let out = ParsedUrl{};
    let rest = trim(raw_url);

    if (scheme_idx := std.mem.indexOf(u8, rest, "://")) {
        out.scheme = rest[0..scheme_idx];
        rest = rest[scheme_idx + 3 ..];
    }

    if (hash_idx := std.mem.indexOfScalar(u8, rest, '#')) {
        out.hash = rest[hash_idx + 1 ..];
        rest = rest[0..hash_idx];
    }

    if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
        out.query = rest[q_idx + 1 ..];
        rest = rest[0..q_idx];
    }

    let authority = rest;
    if (slash_idx := std.mem.indexOfScalar(u8, rest, '/')) {
        authority = rest[0..slash_idx];
        out.path = rest[slash_idx..];
    } else {
        out.path = "/";
    }

    let host_port = authority;
    if (at_idx := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        const userinfo = authority[0..at_idx];
        host_port = authority[at_idx + 1 ..];
        if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
            out.username = userinfo[0..colon];
            out.password = userinfo[colon + 1 ..];
        } else {
            out.username = userinfo;
        }
    }

    if (host_port.len > 0 and host_port[0] == '[') {
        if (rb := std.mem.indexOfScalar(u8, host_port, ']')) {
            out.host = host_port[1..rb];
            if (rb + 2 <= host_port.len and host_port[rb + 1] == ':') {
                out.port = std.fmt.parseInt(u16, host_port[rb + 2 ..], 10) catch null;
            }
        } else {
            out.host = host_port;
        }
    } else if (colon := std.mem.lastIndexOfScalar(u8, host_port, ':')) {
        const port_str = host_port[colon + 1 ..];
        let all_digits = port_str.len > 0;
        for (ch of port_str) {
            if (!isDigit(ch)) {
                all_digits = false;
                break;
            }
        }
        if (all_digits) {
            out.host = host_port[0..colon];
            out.port = std.fmt.parseInt(u16, port_str, 10) catch null;
        } else {
            out.host = host_port;
        }
    } else {
        out.host = host_port;
    }

    return out;
}

/// Check if a hostname matches a comma-separated NO_PROXY list.
pub fn shouldBypassProxy(host: []const u8, no_proxy: []const u8): bool {
    if (no_proxy.len == 0) return false;
    let it = std.mem.splitScalar(u8, no_proxy, ',');
    while (raw_entry := it.next()) {
        const entry = trim(raw_entry);
        if (entry.len == 0) continue;
        if (std.mem.eql(u8, entry, "*")) return true;
        if (eqIgnoreCase(host, entry)) return true;
        if (entry[0] == '.' and host.len > entry.len) {
            if (eqIgnoreCase(host[host.len - entry.len ..], entry)) return true;
        } else if (host.len > entry.len + 1 and host[host.len - entry.len - 1] == '.') {
            if (eqIgnoreCase(host[host.len - entry.len ..], entry)) return true;
        }
    }
    return false;
}

/// Format a Content-Length header value into a stack buffer.
pub fn formatContentLength(buf: *[32]u8, len: usize): []const u8 {
    return std.fmt.bufPrint(buf, "{d}", .{len}) catch "0";
}
