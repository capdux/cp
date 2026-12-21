// WHATWG URLPattern quirks, special-scheme rules, and component canonicalizers.
// Mirrors crates.io/urlpattern@0.6.0 src/quirks.rs & src/canonicalize_and_process.rs,
// reusing cap:url/normalize for default ports and dot-segment removal.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { defaultPortForScheme, removeDotSegments } from "cap:url/normalize";
import { UrlPatternErr } from "./error.cp";

pub fn asciiLowerByte(c: u8): u8 {
    if (c >= 'A' and c <= 'Z') return c + 32;
    return c;
}

pub fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) return false;
    }
    return true;
}

/// Returns true iff `scheme` is a WHATWG special scheme (`http`, `https`, `ws`, `wss`, `ftp`, `file`).
pub fn isSpecialScheme(scheme: []const u8): bool {
    return asciiEqlIgnoreCase(scheme, "http") or
        asciiEqlIgnoreCase(scheme, "https") or
        asciiEqlIgnoreCase(scheme, "ws") or
        asciiEqlIgnoreCase(scheme, "wss") or
        asciiEqlIgnoreCase(scheme, "ftp") or
        asciiEqlIgnoreCase(scheme, "file");
}

/// Returns the default port string for a special scheme (e.g. `"80"` for `"http"`), or `""`.
pub fn defaultPortForProtocol(protocol: []const u8): []const u8 {
    const p = defaultPortForScheme(protocol) orelse return "";
    return switch (p) {
        80 => "80",
        443 => "443",
        21 => "21",
        else => "",
    };
}

pub fn stripTrailingColon(s: []const u8): []const u8 {
    if (s.len > 0 and s[s.len - 1] == ':') return s[0..(s.len - 1)];
    return s;
}

pub fn stripLeadingQuestion(s: []const u8): []const u8 {
    if (s.len > 0 and s[0] == '?') return s[1..];
    return s;
}

pub fn stripLeadingHash(s: []const u8): []const u8 {
    if (s.len > 0 and s[0] == '#') return s[1..];
    return s;
}

pub fn isAbsolutePathname(input: []const u8, is_special: bool): bool {
    if (input.len == 0) return false;
    if (input[0] == '/') return true;
    if (is_special and input[0] == '\\') return true;
    if (input.len >= 2 and input[0] == '\\' and input[1] == '/') return true;
    if (input.len >= 2 and input[0] == '{' and input[1] == '/') return true;
    return false;
}

/// Escapes pattern metacharacters in a base URL component before treating it as a pattern literal.
pub fn processBaseUrlString(allocator: std.mem.Allocator, input: []const u8, is_pattern: bool): ([]u8)! {
    if (!is_pattern) return unsafe { allocator.dupe(u8, input) };
    let out = OwnedBytes.init(allocator);
    for (c of input) {
        switch (c) {
            '+', '*', '?', ':', '{', '}', '(', ')', '\\' => {
                try out.appendByte('\\');
                try out.appendByte(c);
            },
            else => try out.appendByte(c),
        }
    }
    return out.toOwnedSlice();
}

/// Lowercases and validates a URL protocol string (stripping optional trailing `:`).
pub fn canonicalizeProtocol(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    const raw = stripTrailingColon(input);
    if (raw.len == 0) return unsafe { allocator.alloc(u8, 0) };
    let out = try unsafe { allocator.alloc(u8, raw.len) };
    errdefer { unsafe { allocator.free(out); } }
    for (i of 0..raw.len) {
        const c = asciiLowerByte(raw[i]);
        const ok = (c >= 'a' and c <= 'z') or
            (i > 0 and ((c >= '0' and c <= '9') or c == '+' or c == '-' or c == '.'));
        if (!ok) return UrlPatternErr.InvalidProtocol;
        out[i] = c;
    }
    return out;
}

pub fn canonicalizeUsername(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return unsafe { allocator.dupe(u8, input) };
}

pub fn canonicalizePassword(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return unsafe { allocator.dupe(u8, input) };
}

/// Lowercases an ASCII hostname (validating no forbidden spaces/control chars).
pub fn canonicalizeHostname(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    if (input.len == 0) return unsafe { allocator.alloc(u8, 0) };
    let out = try unsafe { allocator.alloc(u8, input.len) };
    errdefer { unsafe { allocator.free(out); } }
    for (i of 0..input.len) {
        const c = input[i];
        if (c <= 0x20 or c == 0x7F or c == '/' or c == '?' or c == '#') {
            return UrlPatternErr.InvalidHostname;
        }
        out[i] = asciiLowerByte(c);
    }
    return out;
}

/// Lowercases an IPv6 bracketed hostname (validating hex digits, `:`, `[`, `]`).
pub fn canonicalizeIpv6Hostname(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = try unsafe { allocator.alloc(u8, input.len) };
    errdefer { unsafe { allocator.free(out); } }
    for (i of 0..input.len) {
        const c = asciiLowerByte(input[i]);
        const ok = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or c == '[' or c == ']' or c == ':';
        if (!ok) return UrlPatternErr.InvalidHostname;
        out[i] = c;
    }
    return out;
}

/// Canonicalizes a port string (validating 0..65535 and stripping default port for the protocol).
pub fn canonicalizePort(allocator: std.mem.Allocator, input: []const u8, protocol: ([]const u8)?): ([]u8)! {
    if (input.len == 0) return unsafe { allocator.alloc(u8, 0) };
    let val: u32 = 0;
    for (c of input) {
        if (c < '0' or c > '9') return UrlPatternErr.InvalidPort;
        val = val * 10 + (c - '0');
        if (val > 65535) return UrlPatternErr.InvalidPort;
    }
    let num_buf: [16]u8 = undefined;
    const norm = try std.fmt.bufPrint(&num_buf, "{d}", .{val});
    if (proto := protocol) {
        const def = defaultPortForProtocol(proto);
        if (def.len > 0 and std.mem.eql(u8, def, norm)) {
            return unsafe { allocator.alloc(u8, 0) };
        }
    }
    return unsafe { allocator.dupe(u8, norm) };
}

/// Canonicalizes a hierarchical pathname (normalizing backslashes and resolving `.` / `..` segments).
pub fn canonicalizePathname(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    if (input.len == 0) return unsafe { allocator.alloc(u8, 0) };
    const leading_slash = input[0] == '/';
    let buf = OwnedBytes.init(allocator);
    if (!leading_slash) {
        try buf.appendSlice("/-");
    }
    for (c of input) {
        try buf.appendByte(if (c == '\\') '/' else c);
    }
    let resolved_buf: [4096]u8 = undefined;
    const resolved = removeDotSegments(buf.items, &resolved_buf) orelse buf.items;
    if (!leading_slash) {
        if (resolved.len >= 2 and resolved[0] == '/' and resolved[1] == '-') {
            return unsafe { allocator.dupe(u8, resolved[2..]) };
        }
    }
    return unsafe { allocator.dupe(u8, resolved) };
}

pub fn canonicalizeOpaquePathname(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return unsafe { allocator.dupe(u8, input) };
}

pub fn canonicalizeSearch(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return unsafe { allocator.dupe(u8, stripLeadingQuestion(input)) };
}

pub fn canonicalizeHash(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return unsafe { allocator.dupe(u8, stripLeadingHash(input)) };
}

/// Parsed URL components for base URL resolution and URL input matching.
pub struct ParsedUrl {
    protocol: []u8;
    username: []u8;
    password: []u8;
    hostname: []u8;
    port: []u8;
    pathname: []u8;
    search: []u8;
    hash: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.protocol); }
        unsafe { allocator.free(_.username); }
        unsafe { allocator.free(_.password); }
        unsafe { allocator.free(_.hostname); }
        unsafe { allocator.free(_.port); }
        unsafe { allocator.free(_.pathname); }
        unsafe { allocator.free(_.search); }
        unsafe { allocator.free(_.hash); }
    }
}

/// Parses an absolute URL string (with optional base URL) into its 8 canonical WHATWG components.
pub fn parseUrlString(allocator: std.mem.Allocator, input: []const u8, base_url: ([]const u8)?): ParsedUrl! {
    const trimmed = std.mem.trim(u8, input, " \t\r\n");

    // Detect scheme `^[A-Za-z][A-Za-z0-9+.-]*:`
    let scheme_end: usize? = null;
    if (trimmed.len > 1 and ((trimmed[0] >= 'a' and trimmed[0] <= 'z') or (trimmed[0] >= 'A' and trimmed[0] <= 'Z'))) {
        let i: usize = 1;
        while (i < trimmed.len) {
            const c = trimmed[i];
            if (c == ':') {
                scheme_end = i;
                break;
            }
            const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or
                (c >= '0' and c <= '9') or c == '+' or c == '-' or c == '.';
            if (!ok) break;
            i += 1;
        }
    }

    if (scheme_end == null) {
        const bstr = base_url orelse return UrlPatternErr.BaseUrlRequired;
        let base = try parseUrlString(allocator, bstr, null);
        defer base.deinit(allocator);
        return resolveRelativeUrl(allocator, trimmed, base);
    }

    const s_end = scheme_end.?;
    const proto = try canonicalizeProtocol(allocator, trimmed[0..s_end]);
    errdefer { unsafe { allocator.free(proto); } }
    const special = isSpecialScheme(proto);

    let rest = trimmed[(s_end + 1)..];
    let username: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(username); } }
    let password: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(password); } }
    let hostname: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(hostname); } }
    let port: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(port); } }
    let pathname: []u8 = undefined;
    let search: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(search); } }
    let hash: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(hash); } }

    // Strip #hash
    if (hash_pos := std.mem.indexOfScalar(u8, rest, '#')) {
        unsafe { allocator.free(hash); }
        hash = try unsafe { allocator.dupe(u8, rest[(hash_pos + 1)..]) };
        rest = rest[0..hash_pos];
    }
    // Strip ?search
    if (q_pos := std.mem.indexOfScalar(u8, rest, '?')) {
        unsafe { allocator.free(search); }
        search = try unsafe { allocator.dupe(u8, rest[(q_pos + 1)..]) };
        rest = rest[0..q_pos];
    }

    const has_authority = rest.len >= 2 and rest[0] == '/' and rest[1] == '/';
    if (has_authority) {
        rest = rest[2..];
        let auth_end = rest.len;
        for (i of 0..rest.len) {
            if (rest[i] == '/' or (special and rest[i] == '\\')) {
                auth_end = i;
                break;
            }
        }
        const authority = rest[0..auth_end];
        rest = rest[auth_end..];

        let hostport = authority;
        if (at_pos := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const userinfo = authority[0..at_pos];
            hostport = authority[(at_pos + 1)..];
            if (colon_pos := std.mem.indexOfScalar(u8, userinfo, ':')) {
                unsafe { allocator.free(username); }
                username = try unsafe { allocator.dupe(u8, userinfo[0..colon_pos]) };
                unsafe { allocator.free(password); }
                password = try unsafe { allocator.dupe(u8, userinfo[(colon_pos + 1)..]) };
            } else {
                unsafe { allocator.free(username); }
                username = try unsafe { allocator.dupe(u8, userinfo) };
            }
        }

        if (hostport.len > 0 and hostport[0] == '[') {
            const close_b = std.mem.indexOfScalar(u8, hostport, ']') orelse return UrlPatternErr.InvalidHostname;
            unsafe { allocator.free(hostname); }
            hostname = try canonicalizeIpv6Hostname(allocator, hostport[0..(close_b + 1)]);
            if (close_b + 1 < hostport.len and hostport[close_b + 1] == ':') {
                unsafe { allocator.free(port); }
                port = try canonicalizePort(allocator, hostport[(close_b + 2)..], proto);
            }
        } else if (colon_pos := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            unsafe { allocator.free(hostname); }
            hostname = try canonicalizeHostname(allocator, hostport[0..colon_pos]);
            unsafe { allocator.free(port); }
            port = try canonicalizePort(allocator, hostport[(colon_pos + 1)..], proto);
        } else {
            unsafe { allocator.free(hostname); }
            hostname = try canonicalizeHostname(allocator, hostport);
        }

        if (rest.len == 0 and special) {
            pathname = try unsafe { allocator.dupe(u8, "/") };
        } else {
            pathname = try canonicalizePathname(allocator, rest);
        }
    } else {
        pathname = if (special) try canonicalizePathname(allocator, rest) else try canonicalizeOpaquePathname(allocator, rest);
    }

    return ParsedUrl {
        .protocol = proto,
        .username = username,
        .password = password,
        .hostname = hostname,
        .port = port,
        .pathname = pathname,
        .search = search,
        .hash = hash,
    };
}

fn resolveRelativeUrl(allocator: std.mem.Allocator, rel: []const u8, base: ParsedUrl): ParsedUrl! {
    if (rel.len >= 2 and rel[0] == '/' and rel[1] == '/') {
        const full = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ base.protocol, rel });
        defer { unsafe { allocator.free(full); } }
        return parseUrlString(allocator, full, null);
    }
    let rest = rel;
    let hash_val: []u8 = try unsafe { allocator.alloc(u8, 0) };
    errdefer { unsafe { allocator.free(hash_val); } }
    let search_val: []u8 = undefined;
    let has_search = false;
    let has_hash = false;

    if (hp := std.mem.indexOfScalar(u8, rest, '#')) {
        unsafe { allocator.free(hash_val); }
        hash_val = try unsafe { allocator.dupe(u8, rest[(hp + 1)..]) };
        rest = rest[0..hp];
        has_hash = true;
    }
    if (qp := std.mem.indexOfScalar(u8, rest, '?')) {
        search_val = try unsafe { allocator.dupe(u8, rest[(qp + 1)..]) };
        rest = rest[0..qp];
        has_search = true;
    } else {
        search_val = try unsafe { allocator.alloc(u8, 0) };
    }
    errdefer { unsafe { allocator.free(search_val); } }

    let path_val: []u8 = undefined;
    if (rest.len == 0) {
        path_val = try unsafe { allocator.dupe(u8, base.pathname) };
        if (!has_search) {
            unsafe { allocator.free(search_val); }
            search_val = try unsafe { allocator.dupe(u8, base.search) };
        }
        if (!has_hash and !has_search) {
            unsafe { allocator.free(hash_val); }
            hash_val = try unsafe { allocator.dupe(u8, base.hash) };
        }
    } else if (rest[0] == '/') {
        path_val = try canonicalizePathname(allocator, rest);
    } else {
        const slash = std.mem.lastIndexOfScalar(u8, base.pathname, '/');
        const dir = if (sp := slash) base.pathname[0..(sp + 1)] else "/";
        const joined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ dir, rest });
        defer { unsafe { allocator.free(joined); } }
        path_val = try canonicalizePathname(allocator, joined);
    }

    return ParsedUrl {
        .protocol = try unsafe { allocator.dupe(u8, base.protocol) },
        .username = try unsafe { allocator.dupe(u8, base.username) },
        .password = try unsafe { allocator.dupe(u8, base.password) },
        .hostname = try unsafe { allocator.dupe(u8, base.hostname) },
        .port = try unsafe { allocator.dupe(u8, base.port) },
        .pathname = path_val,
        .search = search_val,
        .hash = hash_val,
    };
}
