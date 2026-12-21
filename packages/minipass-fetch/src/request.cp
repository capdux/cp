const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { AbortSignal } from "./errors.cp";
import { Headers, HeaderPair, headersNew, headersDeinit, headersAppend, headersHas, headersSet, headersClone, headersFromPairs } from "./headers.cp";
import { Body, BodyKind, BodyOptions, bodyEmpty, bodyFromText, bodyDeinit, bodyClone, bodyGetTotalBytes, extractContentType } from "./body.cp";

pub const DEFAULT_USER_AGENT: string = "minipass-fetch/6.0.1 (+https://github.com/npm/minipass-fetch)";

pub enum RedirectMode {
    follow,
    manual,
    err,
}

pub struct ParsedUrl {
    href: string,
    protocol: string,
    hostname: string,
    port: u16?,
    pathname: string,
    search: string,
    origin: string,
}

pub fn parseUrl(allocator: std.mem.Allocator, rawUrl: string): !ParsedUrl {
    const colon = std.mem.indexOfScalar(u8, rawUrl, ':') orelse return error.InvalidUrl;
    const protocol = rawUrl[0 .. colon + 1];
    if (eqIgnoreCase(protocol, "data:")) {
        const rest = rawUrl[colon + 1 ..];
        const qPos = std.mem.indexOfScalar(u8, rest, '?');
        const pathname = if (q := qPos) rest[0..q] else rest;
        const search = if (q := qPos) rest[q..] else "";
        return ParsedUrl {
            href: try unsafe { allocator.dupe(u8, rawUrl) },
            protocol: try unsafe { allocator.dupe(u8, "data:") },
            hostname: try unsafe { allocator.alloc(u8, 0) },
            port: null,
            pathname: try unsafe { allocator.dupe(u8, pathname) },
            search: try unsafe { allocator.dupe(u8, search) },
            origin: try unsafe { allocator.dupe(u8, "null") },
        };
    }

    if (rawUrl.len < colon + 3 || rawUrl[colon + 1] != '/' || rawUrl[colon + 2] != '/') {
        return error.InvalidUrl;
    }
    const afterSlashes = rawUrl[colon + 3 ..];
    const slashIdx = std.mem.indexOfScalar(u8, afterSlashes, '/');
    const qIdx = std.mem.indexOfScalar(u8, afterSlashes, '?');
    let authEnd = afterSlashes.len;
    if (s := slashIdx) {
        if (s < authEnd) authEnd = s;
    }
    if (q := qIdx) {
        if (q < authEnd) authEnd = q;
    }
    const authority = afterSlashes[0..authEnd];
    const hostPort = if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) authority[at + 1 ..] else authority;
    let host = hostPort;
    let port: u16? = null;
    if (pColon := std.mem.lastIndexOfScalar(u8, hostPort, ':')) {
        if (std.mem.indexOfScalar(u8, hostPort, ']') == null) {
            host = hostPort[0..pColon];
            port = std.fmt.parseInt(u16, hostPort[pColon + 1 ..], 10) catch null;
        }
    }

    const tail = afterSlashes[authEnd..];
    const tailQ = std.mem.indexOfScalar(u8, tail, '?');
    const pathPart = if (tail.len == 0) "/" else (if (q := tailQ) (if (q == 0) "/" else tail[0..q]) else tail);
    const searchPart = if (q := tailQ) tail[q..] else "";
    const origin = try std.fmt.allocPrint(allocator, "{s}//{s}", .{ protocol, hostPort });

    return ParsedUrl {
        href: try unsafe { allocator.dupe(u8, rawUrl) },
        protocol: try unsafe { allocator.dupe(u8, protocol) },
        hostname: try unsafe { allocator.dupe(u8, host) },
        port: port,
        pathname: try unsafe { allocator.dupe(u8, pathPart) },
        search: try unsafe { allocator.dupe(u8, searchPart) },
        origin: origin,
    };
}

pub fn parsedUrlDeinit(u: *ParsedUrl, allocator: std.mem.Allocator) {
    unsafe { allocator.free(u.href); }
    unsafe { allocator.free(u.protocol); }
    unsafe { allocator.free(u.hostname); }
    unsafe { allocator.free(u.pathname); }
    unsafe { allocator.free(u.search); }
    unsafe { allocator.free(u.origin); }
}

pub struct RequestInit {
    method: string = "GET",
    headers: []const HeaderPair = &.{},
    bodyText: string? = null,
    redirect: RedirectMode = RedirectMode.follow,
    follow: usize = 20,
    counter: usize = 0,
    compress: bool = true,
    timeout: u64 = 0,
    size: usize = 0,
    signal: (*const AbortSignal)? = null,
    rejectUnauthorized: bool = true,
}

pub struct Request {
    url: ParsedUrl,
    method: string,
    headers: Headers,
    body: Body,
    redirect: RedirectMode,
    follow: usize,
    counter: usize,
    compress: bool,
    signal: (*const AbortSignal)?,
    rejectUnauthorized: bool,
}

pub struct NodeRequestOptions {
    protocol: string,
    hostname: string,
    port: u16?,
    path: string,
    method: string,
    headers: Headers,
    rejectUnauthorized: bool,
}

fn toUpperMethod(allocator: std.mem.Allocator, method: string): !string {
    let out = try unsafe { allocator.alloc(u8, method.len) };
    let i: usize = 0;
    while (i < method.len) {
        const ch = method[i];
        out[i] = if (ch >= 'a' && ch <= 'z') ch - 32 else ch;
        i += 1;
    }
    return out;
}

pub fn requestNew(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Request {
    let parsed = try parseUrl(allocator, urlStr);
    errdefer parsedUrlDeinit(&parsed, allocator);

    const method = try toUpperMethod(allocator, init.method);
    errdefer { unsafe { allocator.free(method); } }

    const isGetHead = std.mem.eql(u8, method, "GET") || std.mem.eql(u8, method, "HEAD");
    if (isGetHead && init.bodyText != null) {
        return error.GetHeadCannotHaveBody;
    }

    let body = if (txt := init.bodyText)
        try bodyFromText(allocator, txt, BodyOptions { size: init.size, timeout: init.timeout })
    else
        bodyEmpty(BodyOptions { size: init.size, timeout: init.timeout });
    errdefer bodyDeinit(&body, allocator);

    let headers = try headersFromPairs(allocator, init.headers);
    errdefer headersDeinit(&headers, allocator);

    if (body.kind != BodyKind.none && !(try headersHas(&headers, "Content-Type"))) {
        if (ct := extractContentType(body.kind, body.contentType)) {
            try headersAppend(&headers, allocator, "Content-Type", ct);
        }
    }

    return Request {
        url: parsed,
        method: method,
        headers: headers,
        body: body,
        redirect: init.redirect,
        follow: init.follow,
        counter: init.counter,
        compress: init.compress,
        signal: init.signal,
        rejectUnauthorized: init.rejectUnauthorized,
    };
}

pub fn requestDeinit(req: *Request, allocator: std.mem.Allocator) {
    parsedUrlDeinit(&req.url, allocator);
    unsafe { allocator.free(req.method); }
    headersDeinit(&req.headers, allocator);
    bodyDeinit(&req.body, allocator);
}

pub fn requestClone(allocator: std.mem.Allocator, req: *const Request): !Request {
    let parsed = try parseUrl(allocator, req.url.href);
    errdefer parsedUrlDeinit(&parsed, allocator);
    const method = try unsafe { allocator.dupe(u8, req.method) };
    errdefer { unsafe { allocator.free(method); } }
    let headers = try headersClone(&req.headers, allocator);
    errdefer headersDeinit(&headers, allocator);
    let body = try bodyClone(allocator, &req.body);
    errdefer bodyDeinit(&body, allocator);
    return Request {
        url: parsed,
        method: method,
        headers: headers,
        body: body,
        redirect: req.redirect,
        follow: req.follow,
        counter: req.counter,
        compress: req.compress,
        signal: req.signal,
        rejectUnauthorized: req.rejectUnauthorized,
    };
}

pub fn getNodeRequestOptions(allocator: std.mem.Allocator, req: *const Request): !NodeRequestOptions {
    if (!eqIgnoreCase(req.url.protocol, "http:") && !eqIgnoreCase(req.url.protocol, "https:")) {
        return error.UnsupportedProtocol;
    }
    let headers = try headersClone(&req.headers, allocator);
    errdefer headersDeinit(&headers, allocator);

    if (!(try headersHas(&headers, "Accept"))) {
        try headersSet(&headers, allocator, "Accept", "*/*");
    }
    if (!(try headersHas(&headers, "Connection"))) {
        try headersSet(&headers, allocator, "Connection", "close");
    }
    if (!(try headersHas(&headers, "User-Agent"))) {
        try headersSet(&headers, allocator, "User-Agent", DEFAULT_USER_AGENT);
    }
    if (req.compress && !(try headersHas(&headers, "Accept-Encoding"))) {
        try headersSet(&headers, allocator, "Accept-Encoding", "gzip,deflate");
    }
    if (!(try headersHas(&headers, "Content-Length"))) {
        if (total := bodyGetTotalBytes(&req.body)) {
            if (total > 0 || std.mem.eql(u8, req.method, "POST") || std.mem.eql(u8, req.method, "PUT")) {
                const lenStr = try std.fmt.allocPrint(allocator, "{d}", .{total});
                defer { unsafe { allocator.free(lenStr); } }
                try headersSet(&headers, allocator, "Content-Length", lenStr);
            }
        }
    }

    const path = try std.fmt.allocPrint(allocator, "{s}{s}", .{ req.url.pathname, req.url.search });
    return NodeRequestOptions {
        protocol: req.url.protocol,
        hostname: req.url.hostname,
        port: req.url.port,
        path: path,
        method: req.method,
        headers: headers,
        rejectUnauthorized: req.rejectUnauthorized,
    };
}

pub fn nodeRequestOptionsDeinit(opts: *NodeRequestOptions, allocator: std.mem.Allocator) {
    unsafe { allocator.free(opts.path); }
    headersDeinit(&opts.headers, allocator);
}
