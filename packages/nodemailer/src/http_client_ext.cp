// packages/nodemailer/src/http_client_ext.cp
// HTTP/1.1 wire response parser, RFC 7230 chunked transfer-encoding decoder,
// redirect location resolver, and OAuth2 JSON token response parser.

import { trim } from "cap:ascii";

const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub const HttpResponseHeader = struct {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
};

pub const ParsedHttpResponse = struct {
    status_code: u16,
    reason_phrase: []u8,
    headers: std.ArrayList(HttpResponseHeader),
    body: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.reason_phrase); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        unsafe { alloc.free(_.body); }
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn isChunked(): bool {
        if (te := _.getHeader("transfer-encoding")) {
            return std.mem.indexOf(u8, te, "chunked") != null;
        }
        return false;
    }

    pub fn isOk(): bool {
        return _.status_code >= 200 and _.status_code < 300;
    }
};

pub fn parseHttpResponse(alloc: std.mem.Allocator, raw: []const u8): !ParsedHttpResponse {
    let hdr_end: usize = raw.len;
    let body_start: usize = raw.len;
    if (pos := std.mem.indexOf(u8, raw, "\r\n\r\n")) {
        hdr_end = pos;
        body_start = pos + 4;
    } else if (pos := std.mem.indexOf(u8, raw, "\n\n")) {
        hdr_end = pos;
        body_start = pos + 2;
    }

    const hdr_block = raw[0..hdr_end];
    let it = std.mem.splitScalar(u8, hdr_block, '\n');
    const status_line_raw = it.next() orelse return error.InvalidHttpResponse;
    const status_line = trim(status_line_raw);

    // HTTP/1.1 200 OK
    const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') orelse return error.InvalidHttpStatusLine;
    const after_ver = trim(status_line[sp1 + 1 ..]);
    const sp2 = std.mem.indexOfScalar(u8, after_ver, ' ') orelse after_ver.len;
    const code = std.fmt.parseInt(u16, after_ver[0..sp2], 10) catch return error.InvalidHttpStatusCode;
    const reason = if (sp2 < after_ver.len) trim(after_ver[sp2 + 1 ..]) else "";

    let headers = ManagedVec<HttpResponseHeader>.init(alloc);
    errdefer {
        for (*h of headers.items) h.deinit(alloc);
        headers.deinit();
    }

    while (line_raw := it.next()) {
        const line = trim(line_raw);
        if (line.len == 0) continue;
        if (col := std.mem.indexOfScalar(u8, line, ':')) {
            const k = try unsafe { alloc.dupe(u8, trim(line[0..col])) };
            errdefer { unsafe { alloc.free(k); } }
            const v = try unsafe { alloc.dupe(u8, trim(line[col + 1 ..])) };
            try headers.push(.{ name: k, value: v });
        }
    }

    let is_chunked = false;
    for (h of headers.items) {
        if (std.ascii.eqlIgnoreCase(h.name, "transfer-encoding") and std.mem.indexOf(u8, h.value, "chunked") != null) {
            is_chunked = true;
            break;
        }
    }

    const raw_body = raw[body_start..];
    const body = if (is_chunked) try decodeChunkedBody(alloc, raw_body) else try unsafe { alloc.dupe(u8, raw_body) };
    errdefer { unsafe { alloc.free(body); } }

    const dup_reason = try unsafe { alloc.dupe(u8, reason) };
    return .{
        status_code: code,
        reason_phrase: dup_reason,
        headers: headers,
        body: body,
    };
}

/// Decode RFC 7230 Section 4.1 Transfer-Encoding: chunked body.
pub fn decodeChunkedBody(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let pos: usize = 0;
    while (pos < raw.len) {
        const crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse break;
        let size_str = trim(raw[pos..crlf]);
        if (semi := std.mem.indexOfScalar(u8, size_str, ';')) {
            size_str = trim(size_str[0..semi]);
        }
        const chunk_len = std.fmt.parseInt(usize, size_str, 16) catch return error.InvalidChunkSize;
        pos = crlf + 2;
        if (chunk_len == 0) break;
        if (pos + chunk_len > raw.len) return error.TruncatedChunk;
        try out.appendSlice(raw[pos .. pos + chunk_len]);
        pos += chunk_len;
        if (pos + 2 <= raw.len and raw[pos] == '\r' and raw[pos + 1] == '\n') {
            pos += 2;
        }
    }
    return try out.toOwnedSlice();
}

pub fn resolveRedirectUrl(alloc: std.mem.Allocator, base_origin: []const u8, location: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, location, "http://") or std.mem.startsWith(u8, location, "https://")) {
        return try unsafe { alloc.dupe(u8, location) };
    }
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(base_origin);
    if (location.len > 0 and location[0] != '/') {
        try out.appendByte('/');
    }
    try out.appendSlice(location);
    return try out.toOwnedSlice();
}

pub const OAuth2TokenResponse = struct {
    access_token: ([]u8)? = null,
    refresh_token: ([]u8)? = null,
    token_type: ([]u8)? = null,
    expires_in: u64 = 3600,
    error_code: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.access_token) unsafe { alloc.free(v); }
        if (v := _.refresh_token) unsafe { alloc.free(v); }
        if (v := _.token_type) unsafe { alloc.free(v); }
        if (v := _.error_code) unsafe { alloc.free(v); }
    }

    pub fn isSuccess(): bool {
        return _.access_token != null and _.error_code == null;
    }
};

pub fn parseOAuth2TokenJson(alloc: std.mem.Allocator, json: []const u8): !OAuth2TokenResponse {
    let res = OAuth2TokenResponse{};
    errdefer res.deinit(alloc);

    if (at := extractJsonStr(json, "\"access_token\"")) {
        res.access_token = try unsafe { alloc.dupe(u8, at) };
    }
    if (rt := extractJsonStr(json, "\"refresh_token\"")) {
        res.refresh_token = try unsafe { alloc.dupe(u8, rt) };
    }
    if (tt := extractJsonStr(json, "\"token_type\"")) {
        res.token_type = try unsafe { alloc.dupe(u8, tt) };
    }
    if (ec := extractJsonStr(json, "\"error\"")) {
        res.error_code = try unsafe { alloc.dupe(u8, ec) };
    }
    if (ei := extractJsonNum(json, "\"expires_in\"")) {
        res.expires_in = ei;
    }
    return res;
}

fn extractJsonStr(json: []const u8, key: []const u8): ([]const u8)? {
    const k = std.mem.indexOf(u8, json, key) orelse return null;
    const col = std.mem.indexOfScalarPos(u8, json, k + key.len, ':') orelse return null;
    const q1 = std.mem.indexOfScalarPos(u8, json, col + 1, '"') orelse return null;
    const q2 = std.mem.indexOfScalarPos(u8, json, q1 + 1, '"') orelse return null;
    return json[q1 + 1 .. q2];
}

fn extractJsonNum(json: []const u8, key: []const u8): u64? {
    const k = std.mem.indexOf(u8, json, key) orelse return null;
    let i = (std.mem.indexOfScalarPos(u8, json, k + key.len, ':') orelse return null) + 1;
    while (i < json.len and (json[i] == ' ' or json[i] == '\t')) i += 1;
    const start = i;
    while (i < json.len and json[i] >= '0' and json[i] <= '9') i += 1;
    if (i == start) return null;
    return std.fmt.parseInt(u64, json[start..i], 10) catch null;
}
