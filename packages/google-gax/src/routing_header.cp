// packages/google-gax/src/routing_header.cp
// Pure-CP port of `google-gax@6.18.0` `src/routingHeader.js` and `src/transcoding.js` (AIP-127 HTTP/JSON transcoding).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";

/// Key-value parameter pair used in routing headers and transcoding.
pub struct KeyValueParam {
    pub key: string = "";
    pub value: string = "";
}

/// RFC 3986 percent-encoding for routing header and query parameter values.
pub fn percentEncode(alloc: std.mem.Allocator, input: string): []u8! {
    const hex = "0123456789ABCDEF";
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        const unreserved = (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~';
        if (unreserved) {
            try out.appendByte(ch);
        } else {
            try out.appendByte('%');
            try out.appendByte(hex[(ch >> 4) & 0x0f]);
            try out.appendByte(hex[ch & 0x0f]);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Percent-encode a path segment while preserving `/` for `**` path wildcards.
pub fn percentEncodePath(alloc: std.mem.Allocator, input: string, preserveSlash: bool): []u8! {
    const hex = "0123456789ABCDEF";
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        const unreserved = (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~' ||
            (preserveSlash && ch == '/');
        if (unreserved) {
            try out.appendByte(ch);
        } else {
            try out.appendByte('%');
            try out.appendByte(hex[(ch >> 4) & 0x0f]);
            try out.appendByte(hex[ch & 0x0f]);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Decode a percent-encoded string (`%2F` -> `/`).
pub fn percentDecode(alloc: std.mem.Allocator, input: string): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = fromHex(input[i + 1]);
            const lo = fromHex(input[i + 2]);
            if (hi != null && lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

fn fromHex(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Build `x-goog-request-params` header string from key-value pairs (`routingHeader.fromParams`).
pub fn buildRoutingHeader(alloc: std.mem.Allocator, params: []const KeyValueParam): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < params.len) {
        if (i > 0) try out.appendByte('&');
        const ek = try percentEncode(alloc, params[i].key);
        defer { unsafe { alloc.free(ek); } }
        const ev = try percentEncode(alloc, params[i].value);
        defer { unsafe { alloc.free(ev); } }
        try out.appendSlice(ek);
        try out.appendByte('=');
        try out.appendSlice(ev);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Parse an `x-goog-request-params` header back into key-value pairs.
pub fn parseRoutingHeader(alloc: std.mem.Allocator, header: string): std.ArrayListUnmanaged(KeyValueParam)! {
    let out: std.ArrayListUnmanaged(KeyValueParam) = .empty;
    errdefer out.deinit(alloc);
    if (header.len == 0) return out;
    let it = std.mem.splitScalar(u8, header, '&');
    while (pair := it.next()) {
        if (eqPos := std.mem.indexOfScalar(u8, pair, '=')) {
            try out.append(alloc, KeyValueParam{
                key: pair[0..eqPos],
                value: pair[eqPos + 1 ..],
            });
        }
    }
    return out;
}

/// HTTP verb for `google.api.HttpRule` transcoding (`src/transcoding.js`).
pub enum HttpMethod {
    GET = 0,
    POST = 1,
    PUT = 2,
    PATCH = 3,
    DELETE = 4,
}

pub fn httpMethodStr(m: HttpMethod): string {
    return switch (m) {
        HttpMethod.GET => "GET",
        HttpMethod.POST => "POST",
        HttpMethod.PUT => "PUT",
        HttpMethod.PATCH => "PATCH",
        HttpMethod.DELETE => "DELETE",
    };
}

/// `google.api.HttpRule` binding specification.
pub struct HttpRule {
    pub method: HttpMethod = HttpMethod.GET;
    pub uriTemplate: string = "";
    pub body: string = ""; // "" = no body, "*" = remaining fields, "<field>" = specific field
}

/// Result of transcoding an RPC request according to an `HttpRule` (`transcode()` in `src/transcoding.js`).
pub struct TranscodedRequest {
    pub httpMethod: HttpMethod = HttpMethod.GET;
    pub url: []u8 = "";
    pub queryString: []u8 = "";
    pub bodyField: string = "";
    pub matchedBindings: usize = 0;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.queryString.len > 0) unsafe { alloc.free(_.queryString); }
    }
}

/// Transcode a flat key-value RPC request using an `HttpRule` into HTTP method, expanded URL path,
/// and query string for non-bound fields (`src/transcoding.js`).
pub fn transcodeRequest(alloc: std.mem.Allocator, rule: HttpRule, fields: []const KeyValueParam): TranscodedRequest?! {
    let urlBuf = OwnedBytes.init(alloc);

    let boundKeys = ManagedVec<string>.init(alloc);

    let pos: usize = 0;
    const tpl = rule.uriTemplate;
    while (pos < tpl.len) {
        if (tpl[pos] == '{') {
            const close = std.mem.indexOfScalarPos(u8, tpl, pos, '}') orelse return null;
            const inner = tpl[pos + 1 .. close];
            let fieldName = inner;
            let preserveSlash = false;
            if (eqPos := std.mem.indexOfScalar(u8, inner, '=')) {
                fieldName = inner[0..eqPos];
                const pat = inner[eqPos + 1 ..];
                if (std.mem.indexOf(u8, pat, "**") != null || std.mem.indexOfScalar(u8, pat, '/') != null) {
                    preserveSlash = true;
                }
            }
            const val = findParam(fields, fieldName) orelse {
                urlBuf.deinit();
                return null;
            };
            const enc = try percentEncodePath(alloc, val, preserveSlash);
            defer { unsafe { alloc.free(enc); } }
            try urlBuf.appendSlice(enc);
            try boundKeys.push(fieldName);
            pos = close + 1;
        } else {
            try urlBuf.appendByte(tpl[pos]);
            pos += 1;
        }
    }

    // Remaining fields go into query string if body != "*"
    let qsBuf = OwnedBytes.init(alloc);
    if (!std.mem.eql(u8, rule.body, "*")) {
        let fi: usize = 0;
        let qCount: usize = 0;
        while (fi < fields.len) {
            const fk = fields[fi].key;
            const isBound = containsStr(boundKeys.items, fk);
            const isBodyField = rule.body.len > 0 && std.mem.eql(u8, rule.body, fk);
            if (!isBound && !isBodyField) {
                if (qCount > 0) try qsBuf.appendByte('&');
                const ek = try percentEncode(alloc, fk);
                defer { unsafe { alloc.free(ek); } }
                const ev = try percentEncode(alloc, fields[fi].value);
                defer { unsafe { alloc.free(ev); } }
                try qsBuf.appendSlice(ek);
                try qsBuf.appendByte('=');
                try qsBuf.appendSlice(ev);
                qCount += 1;
            }
            fi += 1;
        }
    }

    return TranscodedRequest{
        httpMethod: rule.method,
        url: try urlBuf.toOwnedSlice(),
        queryString: try qsBuf.toOwnedSlice(),
        bodyField: rule.body,
        matchedBindings: boundKeys.items.len,
    };
}

fn findParam(fields: []const KeyValueParam, key: string): string? {
    let i: usize = 0;
    while (i < fields.len) {
        if (std.mem.eql(u8, fields[i].key, key)) return fields[i].value;
        i += 1;
    }
    return null;
}

fn containsStr(list: []const string, target: string): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], target)) return true;
        i += 1;
    }
    return false;
}
