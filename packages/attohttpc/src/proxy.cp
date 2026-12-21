// attohttpc/src/proxy.cp
// HTTP/HTTPS proxy configuration, NO_PROXY matching, and CONNECT tunnel helpers
// matching crates.io/attohttpc@0.32.0 (src/request/proxy.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, isSpace } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { AttoErrorSet } from "./error.cp";
import { ParsedUrl } from "./url_util.cp";

/// Parsed IPv4 address for NO_PROXY IP & CIDR matching.
pub struct Ipv4Addr {
    pub octets: [4]u8,

    pub static fn parse(raw: []const u8): Ipv4Addr? {
        let octets: [4]u8 = [0, 0, 0, 0];
        let part: usize = 0;
        let i: usize = 0;
        while (i < raw.len and part < 4) {
            const start = i;
            while (i < raw.len and raw[i] != '.') i += 1;
            if (i == start) return null;
            const v = std.fmt.parseInt(u8, raw[start..i], 10) catch return null;
            octets[part] = v;
            part += 1;
            if (i < raw.len and raw[i] == '.') {
                i += 1;
                if (i == raw.len) return null;
            }
        }
        if (part != 4 or i != raw.len) return null;
        return Ipv4Addr { octets: octets };
    }

    pub fn toU32(): u32 {
        return ((_.octets[0] as u32) << 24) |
               ((_.octets[1] as u32) << 16) |
               ((_.octets[2] as u32) << 8) |
               (_.octets[3] as u32);
    }
}

/// Checks whether `host:port` matches a single `NO_PROXY` rule (wildcard `*`, domain suffix, IP, or IPv4/CIDR).
pub fn matchesNoProxyRule(rule_raw: []const u8, host: []const u8, port: u16): bool {
    const rule = std.mem.trim(u8, rule_raw, " \t\r\n");
    if (rule.len == 0) return false;
    if (std.mem.eql(u8, rule, "*")) return true;

    // CIDR match (e.g. 10.0.0.0/8, 192.168.1.0/24)
    if (slash := std.mem.indexOfScalar(u8, rule, '/')) {
        const net_ip = Ipv4Addr.parse(rule[0..slash]) ?? return false;
        const prefix_len = std.fmt.parseInt(u8, rule[slash + 1 ..], 10) catch return false;
        if (prefix_len > 32) return false;
        const target_ip = Ipv4Addr.parse(host) ?? return false;
        if (prefix_len == 0) return true;
        const shift: u5 = @intCast(32 - prefix_len);
        const mask: u32 = (~@as(u32, 0)) << shift;
        return (net_ip.toU32() & mask) == (target_ip.toU32() & mask);
    }

    // Optional :port suffix on rule
    let rule_host = rule;
    let rule_port: u16? = null;
    if (rule[0] != '[') {
        if (colon := std.mem.lastIndexOfScalar(u8, rule, ':')) {
            if (p := std.fmt.parseInt(u16, rule[colon + 1 ..], 10) catch null) {
                rule_host = rule[0..colon];
                rule_port = p;
            }
        }
    }
    if (rp := rule_port) {
        if (rp != port) return false;
    }

    // Strip leading dot from rule for suffix matching
    const clean_rule = if (rule_host.len > 0 and rule_host[0] == '.') rule_host[1..] else rule_host;
    if (clean_rule.len == 0) return false;
    if (eqIgnoreCase(host, clean_rule)) return true;

    // Domain suffix match: `sub.example.com` matches `example.com` or `.example.com`
    if (host.len > clean_rule.len) {
        const prefix_len = host.len - clean_rule.len;
        if (host[prefix_len - 1] == '.' and eqIgnoreCase(host[prefix_len..], clean_rule)) {
            return true;
        }
    }
    return false;
}

/// Immutable proxy routing settings (`attohttpc::ProxySettings`).
pub struct ProxySettings {
    pub allocator: std.mem.Allocator,
    pub http_proxy: ([]u8)?,
    pub https_proxy: ([]u8)?,
    pub no_proxy: std.ArrayList([]u8),

    pub static fn init(allocator: std.mem.Allocator): ProxySettings {
        return ProxySettings {
            allocator: allocator,
            http_proxy: null,
            https_proxy: null,
            no_proxy: .empty,
        };
    }

    pub fn deinit(*_) {
        if (hp := _.http_proxy) unsafe { _.allocator.free(hp); }
        if (sp := _.https_proxy) unsafe { _.allocator.free(sp); }
        for (rule of _.no_proxy.items) {
            unsafe { _.allocator.free(rule); }
        }
        _.no_proxy.deinit(_.allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !ProxySettings {
        let copy = ProxySettings.init(allocator);
        errdefer copy.deinit();
        if (hp := _.http_proxy) copy.http_proxy = try unsafe { allocator.dupe(u8, hp) };
        if (sp := _.https_proxy) copy.https_proxy = try unsafe { allocator.dupe(u8, sp) };
        for (rule of _.no_proxy.items) {
            try copy.no_proxy.append(allocator, try unsafe { allocator.dupe(u8, rule) });
        }
        return copy;
    }

    /// Returns true if `url` should bypass configured proxies due to `no_proxy` rules.
    pub fn isBypassed(url: *const ParsedUrl): bool {
        const port = url.effectivePort() catch 80;
        for (rule of _.no_proxy.items) {
            if (matchesNoProxyRule(rule, url.host, port)) return true;
        }
        return false;
    }

    /// Returns the proxy URL string to use for `target_url`, or `null` for direct connection.
    pub fn proxyForUrl(target_url: *const ParsedUrl): ([]const u8)? {
        if (_.isBypassed(target_url)) return null;
        if (target_url.isHttps()) {
            return _.https_proxy;
        }
        return _.http_proxy;
    }
}

/// Builder for `ProxySettings` (`attohttpc::ProxySettingsBuilder`).
pub struct ProxySettingsBuilder {
    pub settings: ProxySettings,

    pub static fn init(allocator: std.mem.Allocator): ProxySettingsBuilder {
        return ProxySettingsBuilder {
            settings: ProxySettings.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.settings.deinit();
    }

    /// Sets the HTTP proxy URL (e.g. `http://127.0.0.1:8080`).
    pub fn httpProxy(*_, url: []const u8): !void {
        if (old := _.settings.http_proxy) unsafe { _.settings.allocator.free(old); }
        _.settings.http_proxy = try unsafe { _.settings.allocator.dupe(u8, url) };
    }

    /// Sets the HTTPS proxy URL.
    pub fn httpsProxy(*_, url: []const u8): !void {
        if (old := _.settings.https_proxy) unsafe { _.settings.allocator.free(old); }
        _.settings.https_proxy = try unsafe { _.settings.allocator.dupe(u8, url) };
    }

    /// Adds a single `NO_PROXY` host/domain/CIDR pattern.
    pub fn noProxyDomain(*_, pattern: []const u8): !void {
        const trimmed = std.mem.trim(u8, pattern, " \t\r\n");
        if (trimmed.len == 0) return;
        try _.settings.no_proxy.append(_.settings.allocator, try unsafe { _.settings.allocator.dupe(u8, trimmed) });
    }

    /// Parses a comma-separated `NO_PROXY` list (e.g. `localhost,127.0.0.1,.corp.local,10.0.0.0/8`).
    pub fn noProxyList(*_, csv: []const u8): !void {
        let i: usize = 0;
        while (i < csv.len) {
            const start = i;
            while (i < csv.len and csv[i] != ',') i += 1;
            try _.noProxyDomain(csv[start..i]);
            if (i < csv.len and csv[i] == ',') i += 1;
        }
    }

    /// Transfers ownership of the built `ProxySettings`.
    pub fn build(*_): ProxySettings {
        const out = _.settings;
        _.settings = ProxySettings.init(_.settings.allocator);
        return out;
    }
}

/// Builds an HTTP `CONNECT host:port HTTP/1.1` tunnel handshake request (with optional Proxy-Authorization).
pub fn buildConnectRequestAlloc(
    allocator: std.mem.Allocator,
    target_host: []const u8,
    target_port: u16,
    proxy_user: []const u8,
    proxy_pass: []const u8,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    const req_line = try std.fmt.allocPrint(
        allocator,
        "CONNECT {s}:{d} HTTP/1.1\r\nHost: {s}:{d}\r\n",
        .{ target_host, target_port, target_host, target_port },
    );
    defer { unsafe { allocator.free(req_line); } }
    try out.appendSlice(req_line);

    if (proxy_user.len > 0) {
        const creds = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ proxy_user, proxy_pass });
        defer { unsafe { allocator.free(creds); } }
        const enc_len = Base64.encodeLen(creds.len);
        const b64_buf = try unsafe { allocator.alloc(u8, enc_len) };
        defer { unsafe { allocator.free(b64_buf); } }
        const written = Base64.encode(b64_buf, creds);
        try out.appendSlice("Proxy-Authorization: Basic ");
        try out.appendSlice(b64_buf[0..written]);
        try out.appendSlice("\r\n");
    }

    try out.appendSlice("\r\n");
    return out.toOwnedSlice();
}

/// Validates a proxy `CONNECT` response status line (expects 2xx).
pub fn parseConnectResponse(raw: []const u8): !u16 {
    const crlf = std.mem.indexOf(u8, raw, "\r\n") ?? return AttoErrorSet.InvalidResponse;
    const line = raw[0..crlf];
    const sp1 = std.mem.indexOfScalar(u8, line, ' ') ?? return AttoErrorSet.InvalidResponse;
    let rest = line[sp1 + 1 ..];
    while (rest.len > 0 and isSpace(rest[0])) rest = rest[1..];
    if (rest.len < 3) return AttoErrorSet.InvalidResponse;
    const code = std.fmt.parseInt(u16, rest[0..3], 10) catch return AttoErrorSet.InvalidResponse;
    if (code < 200 or code >= 300) return AttoErrorSet.ConnectError;
    return code;
}

export {
    Ipv4Addr,
    matchesNoProxyRule,
    ProxySettings,
    ProxySettingsBuilder,
    buildConnectRequestAlloc,
    parseConnectResponse,
};
