// Source: npm/simple-get@4.0.1 (https://github.com/feross/simple-get, MIT) | Upstream LOC: 108 -> CP LOC: 126 (116.7%)
// HTTP request option normalization, redirect header sanitization, and method helpers.

const std = @import("std");
import { toLowerByte, toUpperByte, eqIgnoreCase } from "cap:ascii";

pub struct Header { pub name: []u8; pub value: []u8; }

pub struct RequestOptions {
    pub url: []const u8 = "";
    pub method: []const u8 = "";
    pub body: ([]const u8)? = null;
    pub form: ([]const u8)? = null;
    pub json: bool = false;
    pub follow_redirects: bool = true;
    pub max_redirects: usize = 10;
}

pub struct NormalizedRequest {
    pub method: []u8;
    pub protocol: []u8;
    pub hostname: []u8;
    pub path: []u8;
    pub body: ([]u8)?;
    pub headers: std.ArrayList(Header);
    pub follow_redirects: bool;
    pub max_redirects: usize;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.method); } unsafe { allocator.free(_.protocol); } unsafe { allocator.free(_.hostname); } unsafe { allocator.free(_.path); }
        if (b := _.body) unsafe { allocator.free(b); }
        for (h of _.headers.items) { unsafe { allocator.free(h.name); } unsafe { allocator.free(h.value); } }
        _.headers.deinit(allocator);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) { if (eqIgnoreCase(h.name, name)) return h.value; }
        return null;
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.headers.items.len) {
            if (eqIgnoreCase(_.headers.items[i].name, name)) {
                unsafe { allocator.free(_.headers.items[i].value); }
                _.headers.items[i].value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        let low = try unsafe { allocator.alloc(u8, name.len) };
        for (i of 0..name.len) low[i] = toLowerByte(name[i]);
        try _.headers.append(allocator, Header{ name: low, value: try unsafe { allocator.dupe(u8, value) } });
    }

    pub fn removeHeader(*_, allocator: std.mem.Allocator, name: []const u8) {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (eqIgnoreCase(_.headers.items[i].name, name)) {
                unsafe { allocator.free(_.headers.items[i].name); }
                unsafe { allocator.free(_.headers.items[i].value); }
                * = _.headers.orderedRemove(i);
            } else i += 1;
        }
    }
}

fn parseUrlParts(raw: []const u8): struct { protocol: []const u8, host: []const u8, path: []const u8 } {
    let rest = raw;
    let proto: []const u8 = "http:";
    if (idx := std.mem.indexOf(u8, rest, "://")) {
        proto = rest[0 .. idx + 1];
        rest = rest[idx + 3 ..];
    } else if (rest.len > 0 && rest[0] == '/') {
        return .{ .protocol = "", .host = "", .path = rest };
    }
    const slash = std.mem.indexOfScalar(u8, rest, '/') orelse rest.len;
    const host_port = rest[0..slash];
    const colon = std.mem.indexOfScalar(u8, host_port, ':') orelse host_port.len;
    return .{ .protocol = proto, .host = host_port[0..colon], .path = if (slash < rest.len) rest[slash..] else "/" };
}

pub fn normalizeRequest(allocator: std.mem.Allocator, opts: RequestOptions): !NormalizedRequest {
    const parts = parseUrlParts(opts.url);
    const has_body = opts.body != null || opts.form != null;
    const raw_method = if (opts.method.len > 0) opts.method else if (has_body) "POST" else "GET";
    let upper_method = try unsafe { allocator.alloc(u8, raw_method.len) };
    for (i of 0..raw_method.len) upper_method[i] = toUpperByte(raw_method[i]);

    let req = NormalizedRequest{
        method: upper_method,
        protocol: try unsafe { allocator.dupe(u8, parts.protocol) },
        hostname: try unsafe { allocator.dupe(u8, parts.host) },
        path: try unsafe { allocator.dupe(u8, parts.path) },
        body: if (b := opts.body) try unsafe { allocator.dupe(u8, b) } else if (f := opts.form) try unsafe { allocator.dupe(u8, f) } else null,
        headers: std.ArrayList(Header).empty,
        follow_redirects: opts.follow_redirects,
        max_redirects: opts.max_redirects,
    };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept-encoding", "gzip, deflate");
    if (opts.form != null) try req.setHeader(allocator, "content-type", "application/x-www-form-urlencoded");
    if (opts.json) {
        try req.setHeader(allocator, "accept", "application/json");
        if (opts.body != null && opts.form == null) try req.setHeader(allocator, "content-type", "application/json");
    }
    return req;
}

pub fn applyRedirect(allocator: std.mem.Allocator, req: *NormalizedRequest, status_code: u16, location: []const u8): !void {
    if (!req.follow_redirects || status_code < 300 || status_code >= 400) return;
    if (req.max_redirects == 0) return error.TooManyRedirects;
    req.max_redirects -= 1;
    req.removeHeader(allocator, "host");
    const next = parseUrlParts(location);
    if (next.host.len > 0 && !std.mem.eql(u8, next.host, req.hostname)) {
        req.removeHeader(allocator, "cookie");
        req.removeHeader(allocator, "authorization");
        unsafe { allocator.free(req.hostname); }
        req.hostname = try unsafe { allocator.dupe(u8, next.host) };
    }
    unsafe { allocator.free(req.path); }
    req.path = try unsafe { allocator.dupe(u8, next.path) };
    if (std.mem.eql(u8, req.method, "POST") && (status_code == 301 || status_code == 302)) {
        unsafe { allocator.free(req.method); } req.method = try unsafe { allocator.dupe(u8, "GET") };
        req.removeHeader(allocator, "content-length"); req.removeHeader(allocator, "content-type");
    }
}
