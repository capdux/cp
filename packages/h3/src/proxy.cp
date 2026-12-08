import { eqIgnoreCase, trim } from "cap:ascii";
import { ServerHeaders, ServerRequest } from "../../srvx/src/index.cp";
import { H3Event } from "./event.cp";
const std = @import("std");

pub struct ProxyOptions {
    pub target: []const u8 = "",
    pub change_origin: bool = true,
    pub x_forwarded_headers: bool = true,
    pub strip_prefix: []const u8 = "",
    pub cookie_domain_rewrite: []const u8 = "",
    pub cookie_path_rewrite: []const u8 = "",
}

pub fn isHopByHopHeader(name: []const u8): bool {
    return eqIgnoreCase(name, "connection") ||
        eqIgnoreCase(name, "keep-alive") ||
        eqIgnoreCase(name, "proxy-authenticate") ||
        eqIgnoreCase(name, "proxy-authorization") ||
        eqIgnoreCase(name, "te") ||
        eqIgnoreCase(name, "trailer") ||
        eqIgnoreCase(name, "transfer-encoding") ||
        eqIgnoreCase(name, "upgrade");
}

pub fn rewriteProxyPath(allocator: std.mem.Allocator, target_base: []const u8, req_path: []const u8, strip_prefix: []const u8): ![]u8 {
    let path = req_path;
    if (strip_prefix.len > 0 && std.mem.startsWith(u8, path, strip_prefix)) {
        path = path[strip_prefix.len..];
    }
    const base = if (target_base.len > 0 && target_base[target_base.len - 1] == '/') target_base[0 .. target_base.len - 1] else target_base;
    if (path.len == 0) return try allocator.dupe(u8, base);
    if (path[0] == '/') return try std.fmt.allocPrint(allocator, "{s}{s}", .{ base, path });
    return try std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, path });
}

pub fn mergeProxyHeaders(allocator: std.mem.Allocator, event: *const H3Event, opts: ProxyOptions): !ServerHeaders {
    let out = ServerHeaders{};
    errdefer out.deinit(allocator);
    for (entry of event.req.headers.entries.items) {
        if (isHopByHopHeader(entry.name)) continue;
        if (opts.change_origin && eqIgnoreCase(entry.name, "host")) continue;
        try out.append(allocator, entry.name, entry.value);
    }
    if (opts.x_forwarded_headers) {
        if (host := event.req.headers.get("host")) {
            try out.set(allocator, "x-forwarded-host", host);
        }
        if (ip := event.req.ip) {
            if (ip.len > 0) {
                if (existing := out.get("x-forwarded-for")) {
                    const combined = try std.fmt.allocPrint(allocator, "{s}, {s}", .{ existing, ip });
                    defer allocator.free(combined);
                    try out.set(allocator, "x-forwarded-for", combined);
                } else {
                    try out.set(allocator, "x-forwarded-for", ip);
                }
            }
        }
        const proto = if (std.mem.startsWith(u8, event.url.protocol, "https")) "https" else "http";
        try out.set(allocator, "x-forwarded-proto", proto);
    }
    return out;
}

pub fn rewriteSetCookieAttr(
    allocator: std.mem.Allocator,
    set_cookie: []const u8,
    attr_name: []const u8,
    new_value: []const u8,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let it = std.mem.splitScalar(u8, set_cookie, ';');
    let first = true;
    while (seg := it.next()) {
        const t = trim(seg);
        if (!first) try out.appendSlice(allocator, "; ");
        first = false;
        if (eq := std.mem.indexOfScalar(u8, t, '=')) {
            const k = trim(t[0..eq]);
            if (eqIgnoreCase(k, attr_name)) {
                if (new_value.len > 0) {
                    try out.appendSlice(allocator, k);
                    try out.append(allocator, '=');
                    try out.appendSlice(allocator, new_value);
                }
                continue;
            }
        }
        try out.appendSlice(allocator, t);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn buildProxyRequest(allocator: std.mem.Allocator, event: *const H3Event, opts: ProxyOptions): !ServerRequest {
    const target_url = try rewriteProxyPath(allocator, opts.target, event.path(), opts.strip_prefix);
    defer allocator.free(target_url);
    let req = try ServerRequest.init(allocator, event.req.method, target_url);
    errdefer req.deinit(allocator);
    if (event.req.body.len > 0) try req.setBody(allocator, event.req.body);
    req.headers.deinit(allocator);
    req.headers = try mergeProxyHeaders(allocator, event, opts);
    return req;
}
