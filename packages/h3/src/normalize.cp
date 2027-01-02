import { eqIgnoreCase, trim } from "cap:ascii";
import { ServerRequest, ServerResponse, ServerHeaders } from "../../srvx/src/index.cp";
import { H3Err, H3Error, createError } from "./error.cp";
import { H3Event, setResponseHeader, setResponseStatus } from "./event.cp";
import { H3, H3HandlerFn, H3MiddlewareFn } from "./app.cp";
import { sendJson, sendText, sendHtml, sendNoContent, sendError } from "./response.cp";
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub struct AcceptCandidate {
    pub value: []u8 = "",
    pub quality: f64 = 1.0,
    pub order: usize = 0,
}

pub fn freeAcceptCandidates(allocator: std.mem.Allocator, list: []AcceptCandidate) {
    for (c of list) unsafe { allocator.free(c.value); }
    if (list.len > 0) unsafe { allocator.free(list); }
}

/// Parse an HTTP `Accept`, `Accept-Encoding`, or `Accept-Language` header into quality-sorted candidates.
pub fn parseAcceptHeader(allocator: std.mem.Allocator, header: []const u8): ![]AcceptCandidate {
    let out = ManagedVec<AcceptCandidate>.init(allocator);
    errdefer {
        for (c of out.items) unsafe { allocator.free(c.value); }
    }
    if (header.len == 0) return try out.toOwnedSlice();

    let it = std.mem.splitScalar(u8, header, ',');
    let order: usize = 0;
    while (part := it.next()) {
        const trimmed = trim(part);
        if (trimmed.len == 0) continue;
        let media = trimmed;
        let q: f64 = 1.0;
        if (semi := std.mem.indexOfScalar(u8, trimmed, ';')) {
            media = trim(trimmed[0..semi]);
            let params_it = std.mem.splitScalar(u8, trimmed[semi + 1 ..], ';');
            while (p := params_it.next()) {
                const pt = trim(p);
                if (pt.len >= 2 && (pt[0] == 'q' || pt[0] == 'Q') && pt[1] == '=') {
                    const parsed: f64? = std.fmt.parseFloat(f64, trim(pt[2..])) catch null;
                    if (qv := parsed) {
                        q = if (qv < 0.0) 0.0 else if (qv > 1.0) 1.0 else qv;
                    }
                }
            }
        }
        if (media.len > 0 && q > 0.0) {
            try out.push(AcceptCandidate{
                value: try unsafe { allocator.dupe(u8, media) },
                quality: q,
                order: order,
            });
            order += 1;
        }
    }

    // Insertion sort descending by quality, preserving original order on tie
    let i: usize = 1;
    while (i < out.items.len) {
        const key = out.items[i];
        let j = i;
        while (j > 0 && out.items[j - 1].quality < key.quality) {
            out.items[j] = out.items[j - 1];
            j -= 1;
        }
        out.items[j] = key;
        i += 1;
    }
    return try out.toOwnedSlice();
}

/// Negotiate the best matching media type from `offered` given an `Accept` header.
pub fn negotiateMediaType(allocator: std.mem.Allocator, accept_header: []const u8, offered: []const []const u8): !([]const u8)? {
    if (offered.len == 0) return null;
    if (accept_header.len == 0) return offered[0];
    const cands = try parseAcceptHeader(allocator, accept_header);
    defer freeAcceptCandidates(allocator, cands);
    for (c of cands) {
        if (std.mem.eql(u8, c.value, "*/*")) return offered[0];
        for (off of offered) {
            if (eqIgnoreCase(c.value, off)) return off;
            if (std.mem.endsWith(u8, c.value, "/*")) {
                const prefix = c.value[0 .. c.value.len - 1];
                if (off.len >= prefix.len && eqIgnoreCase(off[0..prefix.len], prefix)) {
                    return off;
                }
            }
        }
    }
    return null;
}

/// Negotiate preferred encoding (e.g. `br`, `gzip`, `deflate`, `identity`).
pub fn negotiateEncoding(allocator: std.mem.Allocator, accept_encoding: []const u8, supported: []const []const u8): !([]const u8)? {
    if (supported.len == 0) return null;
    if (accept_encoding.len == 0) return null;
    const cands = try parseAcceptHeader(allocator, accept_encoding);
    defer freeAcceptCandidates(allocator, cands);
    for (c of cands) {
        if (std.mem.eql(u8, c.value, "*")) return supported[0];
        for (sup of supported) {
            if (eqIgnoreCase(c.value, sup)) return sup;
        }
    }
    return null;
}

pub enum ResponsePayloadKind {
    Empty,
    Text,
    Html,
    Json,
    Binary,
    Error,
}

pub struct NormalizedPayload {
    pub kind: ResponsePayloadKind = ResponsePayloadKind.Empty,
    pub status: u16 = 200,
    pub body: []u8 = "",
    pub content_type: []u8 = "",

    pub static fn initText(allocator: std.mem.Allocator, text: []const u8): !NormalizedPayload {
        return NormalizedPayload{
            kind: ResponsePayloadKind.Text,
            status: 200,
            body: try unsafe { allocator.dupe(u8, text) },
            content_type: try unsafe { allocator.dupe(u8, "text/plain; charset=utf-8") },
        };
    }

    pub static fn initHtml(allocator: std.mem.Allocator, html: []const u8): !NormalizedPayload {
        return NormalizedPayload{
            kind: ResponsePayloadKind.Html,
            status: 200,
            body: try unsafe { allocator.dupe(u8, html) },
            content_type: try unsafe { allocator.dupe(u8, "text/html; charset=utf-8") },
        };
    }

    pub static fn initJson(allocator: std.mem.Allocator, json: []const u8): !NormalizedPayload {
        return NormalizedPayload{
            kind: ResponsePayloadKind.Json,
            status: 200,
            body: try unsafe { allocator.dupe(u8, json) },
            content_type: try unsafe { allocator.dupe(u8, "application/json; charset=utf-8") },
        };
    }

    pub static fn initBinary(allocator: std.mem.Allocator, bytes: []const u8, content_type: []const u8): !NormalizedPayload {
        return NormalizedPayload{
            kind: ResponsePayloadKind.Binary,
            status: 200,
            body: try unsafe { allocator.dupe(u8, bytes) },
            content_type: try unsafe { allocator.dupe(u8, if (content_type.len > 0) content_type else "application/octet-stream") },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.body.len > 0) unsafe { allocator.free(_.body); }
        if (_.content_type.len > 0) unsafe { allocator.free(_.content_type); }
        _.body = "";
        _.content_type = "";
    }

    pub fn applyToEvent(event: *H3Event, allocator: std.mem.Allocator): !void {
        switch (_.kind) {
            .Empty => { try sendNoContent(event, allocator, 204); }
            .Text => { try sendText(event, allocator, _.body, _.status); }
            .Html => { try sendHtml(event, allocator, _.body, _.status); }
            .Json => { try sendJson(event, allocator, _.body, _.status); }
            .Binary => {
                try setResponseStatus(event, allocator, _.status, null);
                try setResponseHeader(event, allocator, "content-type", _.content_type);
                try event.setBody(allocator, _.body);
            }
            .Error => {
                let err_obj = try createError(allocator, _.status, _.body);
                defer err_obj.deinit(allocator);
                try sendError(event, allocator, &err_obj);
            }
        }
    }
}

pub type H3PluginFn = fn (app: *H3, allocator: std.mem.Allocator) anyerror!void;

pub struct H3Plugin {
    pub name: []const u8 = "",
    pub setup: H3PluginFn,

    pub fn install(app: *H3, allocator: std.mem.Allocator): !void {
        try _.setup(app, allocator);
    }
}

pub fn definePlugin(name: []const u8, setup: H3PluginFn): H3Plugin {
    return H3Plugin{ name: name, setup: setup };
}

pub struct BaseMountedHandler {
    pub base_path: []u8 = "",
    pub handler: H3HandlerFn,

    pub static fn init(allocator: std.mem.Allocator, base: []const u8, handler: H3HandlerFn): !BaseMountedHandler {
        return BaseMountedHandler{
            base_path: try unsafe { allocator.dupe(u8, base) },
            handler: handler,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.base_path.len > 0) unsafe { allocator.free(_.base_path); }
        _.base_path = "";
    }

    pub fn dispatch(event: *H3Event, allocator: std.mem.Allocator): !bool {
        const cur = event.path();
        if (!std.mem.startsWith(u8, cur, _.base_path)) return false;
        const rest = cur[_.base_path.len..];
        if (rest.len > 0 && rest[0] != '/') return false;
        try event.setPathOverride(allocator, if (rest.len > 0) rest else "/");
        try _.handler(event, allocator);
        return true;
    }
}

/// Convert an `H3` app into a `ServerRequest -> ServerResponse` web handler invocation.
pub fn invokeWebHandler(app: *const H3, allocator: std.mem.Allocator, req: *const ServerRequest): !ServerResponse {
    let ev = try H3Event.init(allocator, req.method, req.url, req.body);
    defer ev.deinit(allocator);
    for (hdr of req.headers.entries.items) {
        try ev.req.headers.append(allocator, hdr.name, hdr.value);
    }
    try app.handle(allocator, &ev);
    let resp = try ServerResponse.text(allocator, ev.res.status, ev.res.body);
    errdefer resp.deinit(allocator);
    for (hdr of ev.res.headers.entries.items) {
        try resp.headers.append(allocator, hdr.name, hdr.value);
    }
    return resp;
}

/// Normalize an HTTP method string to uppercase canonical form.
pub fn normalizeMethod(allocator: std.mem.Allocator, method: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.reserve(method.len);
    for (c of method) {
        try out.appendByte(if (c >= 'a' && c <= 'z') c - 32 else c);
    }
    return try out.toOwnedSlice();
}

/// Check if an HTTP status code has no response body per RFC 9110.
pub fn isNullBodyStatus(status: u16): bool {
    return status == 101 || status == 204 || status == 205 || status == 304;
}

/// Append `?accept=<value>` query parameter helper (matching upstream `appendAcceptQuery`).
pub fn appendAcceptQuery(allocator: std.mem.Allocator, url: []const u8, accept: []const u8): ![]u8 {
    if (accept.len == 0) {
        let out = try OwnedBytes.fromSlice(allocator, url);
        return try out.toOwnedSlice();
    }
    const sep: []const u8 = if (std.mem.indexOfScalar(u8, url, '?') != null) "&" else "?";
    return try std.fmt.allocPrint(allocator, "{s}{s}accept={s}", .{ url, sep, accept });
}

/// Append a set of headers from a slice of `[2][]const u8` pairs to an H3Event response.
pub fn setResponseHeaders(event: *H3Event, allocator: std.mem.Allocator, pairs: []const [2][]const u8): !void {
    for (p of pairs) {
        try setResponseHeader(event, allocator, p[0], p[1]);
    }
}

/// Append multiple headers from a slice of `[2][]const u8` pairs to an H3Event response.
pub fn appendResponseHeaders(event: *H3Event, allocator: std.mem.Allocator, pairs: []const [2][]const u8): !void {
    for (p of pairs) {
        try event.res.headers.append(allocator, p[0], p[1]);
    }
}
