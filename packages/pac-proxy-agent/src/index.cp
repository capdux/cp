// Source: npm/pac-proxy-agent@9.1.1 (https://github.com/TooTallNate/proxy-agents, MIT) | Upstream LOC: 230 -> CP LOC: 193 (83.9%)
// PAC (Proxy Auto-Config) directive parser, credential sanitizer, SHA-1 cache, and proxy fallback routing.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { sha1 } from "cap:crypto";
import { eqIgnoreCase } from "cap:ascii";

pub enum ProxyDirectiveKind {
    Direct,
    Proxy,
    Http,
    Https,
    Socks,
    Socks4,
    Socks5,
}

pub struct ProxyDirective {
    pub kind: ProxyDirectiveKind;
    pub target: []u8;
}

pub struct PacOptions {
    pub fallback_to_direct: bool = false;
    pub filename: ([]const u8)? = null;
}

/// Strip leading `pac+` (case-insensitive) prefix from a PAC URI.
pub fn stripPacPrefix(uri: []const u8): []const u8 {
    if (uri.len >= 4 && eqIgnoreCase(uri[0..4], "pac+")) {
        return uri[4..];
    }
    return uri;
}

/// Return true if `host` looks like an IPv4 or IPv6 literal (not a DNS hostname).
pub fn isIpHost(host: []const u8): bool {
    if (host.len == 0) return false;
    if (std.mem.indexOfScalar(u8, host, ':') != null) return true;
    let dots: usize = 0;
    for (ch of host) {
        if (ch == '.') {
            dots += 1;
        } else if (ch < '0' || ch > '9') {
            return false;
        }
    }
    return dots == 3;
}

/// Resolve TLS SNI servername: omit for IP addresses, keep DNS hostnames.
pub fn resolveServername(explicit_servername: ([]const u8)?, host: []const u8): ([]const u8)? {
    if (s := explicit_servername) return s;
    if (host.len > 0 && !isIpHost(host)) return host;
    return null;
}

/// Sanitize embedded credentials in PAC proxy results (e.g. `PROXY user:pass@h:80` -> `PROXY <credentials>@h:80`).
pub fn sanitizeProxyResultCredentials(allocator: std.mem.Allocator, result: []const u8): ![]u8 {
    if (result.len == 0) return unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);

    let first = true;
    let it = std.mem.splitScalar(u8, result, ';');
    while (raw_part := it.next()) {
        const part = std.mem.trim(u8, raw_part, " \t\r\n");
        if (part.len == 0) continue;
        if (!first) try out.appendSlice("; ");
        first = false;

        if (sp := std.mem.indexOfAny(u8, part, " \t")) {
            const kw = part[0..sp];
            const rest = std.mem.trimStart(u8, part[sp..], " \t");
            if (at := std.mem.indexOfScalar(u8, rest, '@')) {
                try out.appendSlice(kw);
                try out.appendSlice(" <credentials>@");
                try out.appendSlice(rest[at + 1 ..]);
                continue;
            }
        }
        try out.appendSlice(part);
    }
    return out.toOwnedSlice();
}

/// Parse a PAC `FindProxyForURL` result string into ordered `ProxyDirective` entries.
pub fn parsePacResult(
    allocator: std.mem.Allocator,
    result: []const u8,
    fallback_to_direct: bool,
): !std.ArrayList(ProxyDirective) {
    let list = std.ArrayList(ProxyDirective).empty;
    errdefer {
        for (d of list.items) unsafe { allocator.free(d.target); }
        list.deinit(allocator);
    }

    const effective = if (std.mem.trim(u8, result, " \t\r\n").len == 0) "DIRECT" else result;
    let has_direct = false;
    let it = std.mem.splitScalar(u8, effective, ';');
    while (raw := it.next()) {
        const entry = std.mem.trim(u8, raw, " \t\r\n");
        if (entry.len == 0) continue;
        const sp = std.mem.indexOfAny(u8, entry, " \t") orelse entry.len;
        const kw = entry[0..sp];
        const target = if (sp < entry.len) std.mem.trim(u8, entry[sp..], " \t") else "";

        const kind: ProxyDirectiveKind = if (eqIgnoreCase(kw, "DIRECT")) blk: {
            has_direct = true;
            break :blk ProxyDirectiveKind.Direct;
        } else if (eqIgnoreCase(kw, "PROXY"))
            ProxyDirectiveKind.Proxy
        else if (eqIgnoreCase(kw, "HTTP"))
            ProxyDirectiveKind.Http
        else if (eqIgnoreCase(kw, "HTTPS"))
            ProxyDirectiveKind.Https
        else if (eqIgnoreCase(kw, "SOCKS4"))
            ProxyDirectiveKind.Socks4
        else if (eqIgnoreCase(kw, "SOCKS5"))
            ProxyDirectiveKind.Socks5
        else if (eqIgnoreCase(kw, "SOCKS"))
            ProxyDirectiveKind.Socks
        else
            continue;

        try list.append(allocator, ProxyDirective{
            kind: kind,
            target: try unsafe { allocator.dupe(u8, target) },
        });
    }

    if (fallback_to_direct && !has_direct) {
        try list.append(allocator, ProxyDirective{
            kind: ProxyDirectiveKind.Direct,
            target: try unsafe { allocator.dupe(u8, "") },
        });
    }
    return list;
}

/// Stateful PAC proxy agent tracking stripped URI, SHA-1 script hash cache, and options.
pub struct PacProxyAgent {
    pub uri: []u8;
    pub opts: PacOptions;
    pub resolver_hash: []u8;
    pub reload_count: usize;

    pub static fn init(allocator: std.mem.Allocator, raw_uri: []const u8, opts: PacOptions): !PacProxyAgent {
        const stripped = stripPacPrefix(raw_uri);
        return PacProxyAgent{
            uri: try unsafe { allocator.dupe(u8, stripped) },
            opts: opts,
            resolver_hash: try unsafe { allocator.dupe(u8, "") },
            reload_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.uri); }
        unsafe { allocator.free(_.resolver_hash); }
    }

    /// Update the cached PAC script if its SHA-1 digest changed; returns true on reload, false on cache hit.
    pub fn updateScript(*_, allocator: std.mem.Allocator, script_source: []const u8): !bool {
        const digest = sha1(script_source);
        if (std.mem.eql(u8, _.resolver_hash, digest)) {
            return false;
        }
        unsafe { allocator.free(_.resolver_hash); }
        _.resolver_hash = try unsafe { allocator.dupe(u8, digest) };
        _.reload_count += 1;
        return true;
    }

    /// Parse a PAC resolver output using this agent's `fallback_to_direct` setting.
    pub fn resolveDirectives(
        allocator: std.mem.Allocator,
        pac_output: []const u8,
    ): !std.ArrayList(ProxyDirective) {
        return parsePacResult(allocator, pac_output, _.opts.fallback_to_direct);
    }

    /// Return the effective filename metadata configured for `PacResolver`.
    pub fn filename(): []const u8 {
        return _.opts.filename orelse _.uri;
    }

    /// Return true if a PAC script has been loaded and hashed at least once.
    pub fn hasResolver(): bool {
        return _.resolver_hash.len > 0;
    }
}
