// packages/google-gax/src/http_transcoder_ext.cp
// Extended AIP-127 HTTP/JSON Transcoding, additionalBindings selection, REST Fallback request/response
// builder, and Retry-After header parsing (`fallbackRest.js`, `fallbackServiceStub.js`, `transcoding.js`).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";
import { KeyValueParam, HttpMethod, HttpRule, TranscodedRequest, transcodeRequest, httpMethodStr, percentEncode } from "./routing_header.cp";
import { Status, statusFromHttpCode } from "./status.cp";

/// Multi-binding `google.api.HttpRule` matcher supporting primary + `additionalBindings`.
pub struct HttpRuleMatcher {
    pub rules: ManagedVec<HttpRule>? = null;

    pub static fn init(): HttpRuleMatcher {
        return HttpRuleMatcher{ rules: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            const v = &_.rules.?;
            v.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: HttpRule): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<HttpRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(rule);
    }

    /// Try each rule in order and return the first successful transcoded HTTP request.
    pub fn matchFirst(alloc: std.mem.Allocator, fields: []const KeyValueParam): TranscodedRequest?! {
        if (_.rules != null) {
            const slice = _.rules.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (res := try transcodeRequest(alloc, slice[i], fields)) {
                    return res;
                }
                i += 1;
            }
        }
        return null;
    }
}

/// Complete REST Fallback HTTP request envelope (`src/fallbackRest.js`).
pub struct FallbackHttpRequest {
    pub method: string = "GET";
    pub fullUrl: []u8 = "";
    pub contentType: string = "application/json";
    pub bodyJson: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fullUrl.len > 0) unsafe { alloc.free(_.fullUrl); }
        if (_.bodyJson.len > 0) unsafe { alloc.free(_.bodyJson); }
    }
}

/// Build a full REST fallback HTTP request from base URL, `HttpRule`, and RPC request fields.
pub fn buildFallbackRestRequest(
    alloc: std.mem.Allocator,
    baseEndpoint: string,
    rule: HttpRule,
    fields: []const KeyValueParam,
    rawBodyJson: string,
): FallbackHttpRequest?! {
    let tr = (try transcodeRequest(alloc, rule, fields)) orelse return null;
    defer tr.deinit(alloc);

    let urlBuf = OwnedBytes.init(alloc);
    try urlBuf.appendSlice("https://");
    try urlBuf.appendSlice(baseEndpoint);
    if (tr.url.len > 0 && tr.url[0] != '/') try urlBuf.appendByte('/');
    try urlBuf.appendSlice(tr.url);
    if (tr.queryString.len > 0) {
        try urlBuf.appendByte('?');
        try urlBuf.appendSlice(tr.queryString);
    }

    const bodyCopy = if (rule.body.len > 0 && rawBodyJson.len > 0)
        try unsafe { alloc.dupe(u8, rawBodyJson) }
    else
        try unsafe { alloc.dupe(u8, "") };

    return FallbackHttpRequest{
        method: httpMethodStr(tr.httpMethod),
        fullUrl: try urlBuf.toOwnedSlice(),
        contentType: "application/json",
        bodyJson: bodyCopy,
    };
}

/// Parse HTTP `Retry-After` header (integer seconds) into milliseconds.
pub fn parseRetryAfterMs(headerVal: string): u64? {
    const s = trim(headerVal);
    if (s.len == 0) return null;
    if (secs := std.fmt.parseInt(u64, s, 10) catch null) {
        return secs * 1000;
    }
    return null;
}

/// Encode a flat list of key-value parameters as a JSON object string (escaping quotes & backslashes).
pub fn encodeFieldsAsJsonObject(alloc: std.mem.Allocator, fields: []const KeyValueParam): []u8! {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('{');
    let i: usize = 0;
    while (i < fields.len) {
        if (i > 0) try out.appendByte(',');
        try appendJsonEscapedStr(&out, fields[i].key);
        try out.appendByte(':');
        try appendJsonEscapedStr(&out, fields[i].value);
        i += 1;
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

fn appendJsonEscapedStr(out: *OwnedBytes, s: string): void! {
    try out.appendByte('"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            else => try out.appendByte(ch),
        }
        i += 1;
    }
    try out.appendByte('"');
}

/// Decoded REST Fallback HTTP response summary (`fallbackRest.js`).
pub struct FallbackHttpResponse {
    pub httpStatus: u16 = 200;
    pub grpcStatus: Status = Status.OK;
    pub isOk: bool = true;
    pub body: string = "";
    pub retryAfterMs: u64? = null;
}

/// Classify a REST Fallback HTTP response into gRPC status + retry-after metadata.
pub fn interpretFallbackResponse(httpStatus: u16, body: string, retryAfterHeader: string): FallbackHttpResponse {
    const st = statusFromHttpCode(httpStatus);
    return FallbackHttpResponse{
        httpStatus: httpStatus,
        grpcStatus: st,
        isOk: st == Status.OK,
        body: body,
        retryAfterMs: parseRetryAfterMs(retryAfterHeader),
    };
}

/// Build `alt=json` or `alt=media` query suffix for Google REST discovery/fallback endpoints.
pub fn appendQueryParam(alloc: std.mem.Allocator, url: string, key: string, value: string): []u8! {
    const ek = try percentEncode(alloc, key);
    defer { unsafe { alloc.free(ek); } }
    const ev = try percentEncode(alloc, value);
    defer { unsafe { alloc.free(ev); } }
    const sep: u8 = if (std.mem.indexOfScalar(u8, url, '?') != null) '&' else '?';
    return std.fmt.allocPrint(alloc, "{s}{c}{s}={s}", .{ url, sep, ek, ev });
}
