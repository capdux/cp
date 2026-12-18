// packages/chromium-bidi/src/bidi_proxy_pac.cp
// Proxy configuration formatting & NO_PROXY bypass matching (`session.ProxyConfiguration` + `browser.createUserContext`).

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { ProxyConfig, ProxyType } from "./parser_session_browser.cp";

/// Format Chromium `Target.createBrowserContext` `proxyServer` string from `ProxyConfig`.
pub fn formatCdpProxyServer(alloc: std.mem.Allocator, cfg: ProxyConfig): []u8! {
    if (cfg.proxyType != ProxyType.Manual) return alloc.dupe(u8, "");
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (cfg.httpProxy.len > 0) {
        try out.appendSlice(alloc, "http=");
        try out.appendSlice(alloc, cfg.httpProxy);
    }
    if (cfg.sslProxy.len > 0) {
        if (out.items.len > 0) try out.append(alloc, ';');
        try out.appendSlice(alloc, "https=");
        try out.appendSlice(alloc, cfg.sslProxy);
    }
    if (cfg.socksProxy.len > 0) {
        if (out.items.len > 0) try out.append(alloc, ';');
        const scheme: string = if (cfg.socksVersion == 4) "socks4://" else "socks5://";
        try out.appendSlice(alloc, scheme);
        try out.appendSlice(alloc, cfg.socksProxy);
    }
    return out.toOwnedSlice(alloc);
}

/// Format Chromium `proxyBypassList` semicolon-separated string from comma-separated `noProxy`.
pub fn formatCdpProxyBypassList(alloc: std.mem.Allocator, noProxyCsv: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, noProxyCsv, ',');
    let count: usize = 0;
    while (raw := it.next()) {
        const entry = trim(raw);
        if (entry.len == 0) continue;
        if (count > 0) try out.append(alloc, ';');
        try out.appendSlice(alloc, entry);
        count += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Evaluate whether `host` matches a comma/semicolon-separated `noProxy` bypass list.
pub fn shouldBypassProxyHost(host: string, bypassList: string): bool {
    if (bypassList.len == 0) return false;
    let it = std.mem.tokenizeAny(u8, bypassList, ",;");
    while (raw := it.next()) {
        const rule = trim(raw);
        if (rule.len == 0) continue;
        if (std.mem.eql(u8, rule, "*") || eqIgnoreCase(rule, "<local>")) return true;
        if (eqIgnoreCase(rule, host)) return true;
        if (rule[0] == '.' && host.len > rule.len) {
            if (eqIgnoreCase(host[host.len - rule.len ..], rule)) return true;
        }
        if (std.mem.startsWith(u8, rule, "*.")) {
            const suffix = rule[1..]; // ".example.com"
            if (host.len > suffix.len && eqIgnoreCase(host[host.len - suffix.len ..], suffix)) return true;
        }
    }
    return false;
}

/// Validate a manual proxy host:port specification.
pub fn isValidProxyHostPort(raw: string): bool {
    const s = trim(raw);
    if (s.len == 0) return false;
    if (std.mem.indexOfScalar(u8, s, ' ') != null) return false;
    if (colon := std.mem.lastIndexOfScalar(u8, s, ':')) {
        if (colon + 1 >= s.len) return false;
        const p = std.fmt.parseInt(u16, s[colon + 1 ..], 10) catch return false;
        return p > 0;
    }
    return true;
}

/// Check if a `ProxyConfig` uses direct connection without proxy servers.
pub fn isDirectProxy(cfg: ProxyConfig): bool {
    return cfg.proxyType == ProxyType.Direct;
}
