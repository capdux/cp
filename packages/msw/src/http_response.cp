// packages/msw/src/http_response.cp
// `HttpResponse` builders (text/json/xml/html/arrayBuffer/formData/error/redirect),
// `delay`, `passthrough`, `bypass`, response decorators, multipart serialization,
// and fluent `HttpResponseBuilder`.
// Mirrors npm/msw@3.0.10 src/http/http-response.ts, src/utils/delay.ts,
// src/utils/passthrough.ts, src/utils/bypass.ts, src/core/utils/response-decorators.ts.
const std = @import("std");
import {
    eqIgnoreCase,
    trim,
    startsWith,
} from "cap:ascii";
import {
    MswError,
    MswHeaders,
    MswRequest,
    MswResponse,
    MswCookie,
    HttpResponseInit,
    ResponseType,
    DelayMode,
    DelayModeKind,
    MultipartField,
    StringPair,
    getHttpStatusMessage,
    appendUint,
    appendJsonEscapedString,
} from "./types.cp";

/// Default realistic network delay bounds in milliseconds (mirrors MSW's `DEFAULT_MIN_RESPONSE_TIME` / `MAX`).
pub const DEFAULT_MIN_RESPONSE_TIME_MS: u64 = 100;
pub const DEFAULT_MAX_RESPONSE_TIME_MS: u64 = 400;

/// Special header name used by MSW to signal `passthrough` and `bypass` intentions.
pub const MSW_INTENTION_HEADER: []const u8 = "x-msw-intention";

/// Default boundary for serialized `HttpResponse.formData()`.
pub const DEFAULT_MULTIPART_BOUNDARY: []const u8 = "----MswFormBoundary7MA4YWxkTrZu0gW";

/// Normalizes an optional `HttpResponseInit` into a concrete `MswResponse` base.
/// Mirrors `core/utils/response-decorators.ts` (`normalizeResponseInit` & `decorateResponse`).
pub fn normalizeAndDecorateResponse(
    alloc: std.mem.Allocator,
    body: []const u8,
    init_opt: HttpResponseInit?,
): MswResponse! {
    const init = init_opt ?? HttpResponseInit {};
    let res = try MswResponse.init(alloc, init.status, body);
    errdefer res.deinit(alloc);

    if (init.status_text.len > 0) {
        try res.setStatusText(alloc, init.status_text);
    }
    res.response_type = init.response_type;

    if (hdrs := init.headers) {
        let i: usize = 0;
        while (i < hdrs.entries.items.len) : (i += 1) {
            const e = hdrs.entries.items[i];
            try res.headers.append(alloc, e.name, e.value);
        }
    }
    return res;
}

/// Static factory namespace mirroring MSW's `HttpResponse` class.
pub struct HttpResponse {
    /// Creates a raw `MswResponse` with optional body and `HttpResponseInit`.
    pub static fn create(
        alloc: std.mem.Allocator,
        body: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        return try normalizeAndDecorateResponse(alloc, body, init_opt);
    }

    /// Creates a network error response (`Response.error()` equivalent: status 0, type `.Error`).
    pub static fn errorResponse(alloc: std.mem.Allocator): MswResponse! {
        let res = try MswResponse.init(alloc, 0, "");
        res.response_type = ResponseType.Error;
        res.is_network_error = true;
        return res;
    }

    /// Creates a `text/plain` response with automatic `Content-Length`.
    pub static fn text(
        alloc: std.mem.Allocator,
        body: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let res = try normalizeAndDecorateResponse(alloc, body, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            try res.headers.set(alloc, "content-type", "text/plain");
            res.is_default_content_type = true;
        }
        if (!res.headers.has("content-length")) {
            let len_buf: [24]u8 = undefined;
            const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{ body.len }) catch "0";
            try res.headers.set(alloc, "content-length", len_str);
        }
        return res;
    }

    /// Creates an `application/json` response from a pre-serialized JSON string with automatic `Content-Length`.
    pub static fn json(
        alloc: std.mem.Allocator,
        json_body: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let res = try normalizeAndDecorateResponse(alloc, json_body, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            try res.headers.set(alloc, "content-type", "application/json");
            res.is_default_content_type = true;
        }
        if (!res.headers.has("content-length")) {
            let len_buf: [24]u8 = undefined;
            const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{ json_body.len }) catch "0";
            try res.headers.set(alloc, "content-length", len_str);
        }
        return res;
    }

    /// Creates an `application/json` response from a slice of string key-value pairs.
    pub static fn jsonObject(
        alloc: std.mem.Allocator,
        fields: []const StringPair,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(alloc);
        try buf.append(alloc, '{');
        let i: usize = 0;
        while (i < fields.len) : (i += 1) {
            if (i > 0) try buf.append(alloc, ',');
            try appendJsonEscapedString(alloc, *buf, fields[i].key);
            try buf.append(alloc, ':');
            try appendJsonEscapedString(alloc, *buf, fields[i].value);
        }
        try buf.append(alloc, '}');
        return try HttpResponse.json(alloc, buf.items, init_opt);
    }

    /// Creates a `text/xml` response.
    pub static fn xml(
        alloc: std.mem.Allocator,
        body: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let res = try normalizeAndDecorateResponse(alloc, body, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            try res.headers.set(alloc, "content-type", "text/xml");
            res.is_default_content_type = true;
        }
        return res;
    }

    /// Creates a `text/html` response.
    pub static fn html(
        alloc: std.mem.Allocator,
        body: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let res = try normalizeAndDecorateResponse(alloc, body, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            try res.headers.set(alloc, "content-type", "text/html");
            res.is_default_content_type = true;
        }
        return res;
    }

    /// Creates an `application/octet-stream` binary response with automatic `Content-Length`.
    pub static fn arrayBuffer(
        alloc: std.mem.Allocator,
        bytes: []const u8,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        let res = try normalizeAndDecorateResponse(alloc, bytes, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            try res.headers.set(alloc, "content-type", "application/octet-stream");
            res.is_default_content_type = true;
        }
        if (!res.headers.has("content-length")) {
            let len_buf: [24]u8 = undefined;
            const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{ bytes.len }) catch "0";
            try res.headers.set(alloc, "content-length", len_str);
        }
        return res;
    }

    /// Creates a `multipart/form-data` response from `MultipartField` entries.
    pub static fn formData(
        alloc: std.mem.Allocator,
        fields: []const MultipartField,
        init_opt: HttpResponseInit?,
    ): MswResponse! {
        const body_bytes = try serializeMultipartFormData(alloc, fields, DEFAULT_MULTIPART_BOUNDARY);
        defer alloc.free(body_bytes);

        let res = try normalizeAndDecorateResponse(alloc, body_bytes, init_opt);
        errdefer res.deinit(alloc);

        if (!res.headers.has("content-type")) {
            let ct_buf: std.ArrayListUnmanaged(u8) = .empty;
            defer ct_buf.deinit(alloc);
            try ct_buf.appendSlice(alloc, "multipart/form-data; boundary=");
            try ct_buf.appendSlice(alloc, DEFAULT_MULTIPART_BOUNDARY);
            try res.headers.set(alloc, "content-type", ct_buf.items);
            res.is_default_content_type = true;
        }
        if (!res.headers.has("content-length")) {
            let len_buf: [24]u8 = undefined;
            const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{ body_bytes.len }) catch "0";
            try res.headers.set(alloc, "content-length", len_str);
        }
        return res;
    }

    /// Creates an HTTP redirect response (`301`, `302`, `303`, `307`, or `308`).
    pub static fn redirect(
        alloc: std.mem.Allocator,
        location: []const u8,
        status: u16,
    ): MswResponse! {
        if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308) {
            return error.InvalidRedirectStatus;
        }
        let res = try MswResponse.init(alloc, status, "");
        errdefer res.deinit(alloc);
        try res.headers.set(alloc, "location", location);
        return res;
    }
}

/// Serializes `MultipartField` entries into a valid RFC 2046 multipart/form-data payload.
pub fn serializeMultipartFormData(
    alloc: std.mem.Allocator,
    fields: []const MultipartField,
    boundary: []const u8,
): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let i: usize = 0;
    while (i < fields.len) : (i += 1) {
        const f = fields[i];
        try buf.appendSlice(alloc, "--");
        try buf.appendSlice(alloc, boundary);
        try buf.appendSlice(alloc, "\r\nContent-Disposition: form-data; name=\"");
        try buf.appendSlice(alloc, f.name);
        try buf.append(alloc, '"');
        if (f.filename.len > 0) {
            try buf.appendSlice(alloc, "; filename=\"");
            try buf.appendSlice(alloc, f.filename);
            try buf.append(alloc, '"');
        }
        try buf.appendSlice(alloc, "\r\n");
        if (f.content_type.len > 0) {
            try buf.appendSlice(alloc, "Content-Type: ");
            try buf.appendSlice(alloc, f.content_type);
            try buf.appendSlice(alloc, "\r\n");
        }
        try buf.appendSlice(alloc, "\r\n");
        try buf.appendSlice(alloc, f.data);
        try buf.appendSlice(alloc, "\r\n");
    }
    try buf.appendSlice(alloc, "--");
    try buf.appendSlice(alloc, boundary);
    try buf.appendSlice(alloc, "--\r\n");
    return try buf.toOwnedSlice(alloc);
}

/// Fluent builder for constructing an `MswResponse` with custom status, headers, cookies, and body.
pub struct HttpResponseBuilder {
    status_code: u16 = 200,
    status_text: []u8 = "",
    headers: MswHeaders = MswHeaders.init(),
    body: []u8 = "",
    response_type: ResponseType = ResponseType.Default,
    delay_ms: u64 = 0,

    pub static fn init(): HttpResponseBuilder {
        return HttpResponseBuilder {
            status_code: 200,
            status_text: "",
            headers: MswHeaders.init(),
            body: "",
            response_type: ResponseType.Default,
            delay_ms: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.status_text.len > 0) alloc.free(_.status_text);
        if (_.body.len > 0) alloc.free(_.body);
        _.headers.deinit(alloc);
        _.status_text = "";
        _.body = "";
    }

    pub fn status(*_, code: u16): *HttpResponseBuilder {
        _.status_code = code;
        return _;
    }

    pub fn statusText(*_, alloc: std.mem.Allocator, text_val: []const u8): (*HttpResponseBuilder)! {
        const dup = try alloc.dupe(u8, text_val);
        if (_.status_text.len > 0) alloc.free(_.status_text);
        _.status_text = dup;
        return _;
    }

    pub fn header(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): (*HttpResponseBuilder)! {
        try _.headers.set(alloc, name, value);
        return _;
    }

    pub fn appendHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): (*HttpResponseBuilder)! {
        try _.headers.append(alloc, name, value);
        return _;
    }

    pub fn cookie(*_, alloc: std.mem.Allocator, c: MswCookie): (*HttpResponseBuilder)! {
        const formatted = try c.formatSetCookie(alloc);
        defer alloc.free(formatted);
        try _.headers.append(alloc, "set-cookie", formatted);
        return _;
    }

    pub fn setCookieHeader(*_, alloc: std.mem.Allocator, raw_cookie: []const u8): (*HttpResponseBuilder)! {
        try _.headers.append(alloc, "set-cookie", raw_cookie);
        return _;
    }

    pub fn delayMs(*_, ms: u64): *HttpResponseBuilder {
        _.delay_ms = ms;
        return _;
    }

    pub fn textBody(*_, alloc: std.mem.Allocator, content: []const u8): (*HttpResponseBuilder)! {
        const dup = try alloc.dupe(u8, content);
        if (_.body.len > 0) alloc.free(_.body);
        _.body = dup;
        if (!_.headers.has("content-type")) {
            try _.headers.set(alloc, "content-type", "text/plain");
        }
        return _;
    }

    pub fn jsonBody(*_, alloc: std.mem.Allocator, json_content: []const u8): (*HttpResponseBuilder)! {
        const dup = try alloc.dupe(u8, json_content);
        if (_.body.len > 0) alloc.free(_.body);
        _.body = dup;
        if (!_.headers.has("content-type")) {
            try _.headers.set(alloc, "content-type", "application/json");
        }
        return _;
    }

    pub fn rawBody(*_, alloc: std.mem.Allocator, bytes: []const u8): (*HttpResponseBuilder)! {
        const dup = try alloc.dupe(u8, bytes);
        if (_.body.len > 0) alloc.free(_.body);
        _.body = dup;
        return _;
    }

    pub fn build(alloc: std.mem.Allocator): MswResponse! {
        let res = try MswResponse.init(alloc, _.status_code, _.body);
        errdefer res.deinit(alloc);
        if (_.status_text.len > 0) {
            try res.setStatusText(alloc, _.status_text);
        }
        res.response_type = _.response_type;
        res.delay_ms = _.delay_ms;
        let i: usize = 0;
        while (i < _.headers.entries.items.len) : (i += 1) {
            const e = _.headers.entries.items[i];
            try res.headers.append(alloc, e.name, e.value);
        }
        return res;
    }
}

/// Computes a realistic random-like network delay in `[100ms, 400ms]` from a seed.
/// Mirrors `utils/delay.ts` (`getRealisticResponseTime`).
pub fn computeRealisticDelayMs(seed: u64): u64 {
    const mixed = (seed *% 6364136223846793005 +% 1442695040888963407) >> 32;
    const span = DEFAULT_MAX_RESPONSE_TIME_MS - DEFAULT_MIN_RESPONSE_TIME_MS + 1;
    return DEFAULT_MIN_RESPONSE_TIME_MS + (mixed % span);
}

/// Result of resolving a `DelayMode`.
pub struct DelayResolution {
    ms: u64 = 0,
    is_infinite: bool = false,
}

/// Resolves a `DelayMode` into concrete delay milliseconds or infinite marker.
/// Mirrors `utils/delay.ts`.
pub fn resolveDelay(mode: DelayMode, seed: u64): DelayResolution {
    return switch (mode.kind) {
        DelayModeKind.Exact => DelayResolution { ms: mode.duration_ms, is_infinite: false },
        DelayModeKind.Real => DelayResolution { ms: computeRealisticDelayMs(seed), is_infinite: false },
        DelayModeKind.Infinite => DelayResolution { ms: 0, is_infinite: true },
    };
}

/// Convenience helper: computes delay milliseconds for a `DelayMode` (returns `null` if infinite).
pub fn delay(mode: DelayMode, seed: u64): u64? {
    const resolved = resolveDelay(mode, seed);
    if (resolved.is_infinite) return null;
    return resolved.ms;
}

/// Creates a sentinel passthrough response telling MSW to perform the request as-is.
/// Mirrors `utils/passthrough.ts`.
pub fn passthrough(alloc: std.mem.Allocator): MswResponse! {
    let res = try MswResponse.init(alloc, 302, "");
    errdefer res.deinit(alloc);
    try res.headers.set(alloc, MSW_INTENTION_HEADER, "passthrough");
    res.is_passthrough = true;
    return res;
}

/// Checks whether `response` is a sentinel `passthrough()` response.
/// Mirrors `utils/passthrough.ts` (`isPassthroughResponse`).
pub fn isPassthroughResponse(response: *const MswResponse): bool {
    if (response.is_passthrough) return true;
    if (response.status == 302) {
        if (val := response.headers.get(MSW_INTENTION_HEADER)) {
            return eqIgnoreCase(val, "passthrough");
        }
    }
    return false;
}

/// Clones `request` and marks it with `x-msw-intention: bypass` so MSW skips interception.
/// Mirrors `utils/bypass.ts`.
pub fn bypass(alloc: std.mem.Allocator, request: *const MswRequest): MswRequest! {
    let cloned = try request.clone(alloc);
    errdefer cloned.deinit(alloc);
    try cloned.headers.set(alloc, MSW_INTENTION_HEADER, "bypass");
    return cloned;
}

/// Returns true if `request` carries the `x-msw-intention: bypass` marker.
pub fn isBypassRequest(request: *const MswRequest): bool {
    return request.isBypassed();
}

/// Returns a copy of `request` with the internal `x-msw-intention` header stripped.
pub fn stripBypassHeader(alloc: std.mem.Allocator, request: *const MswRequest): MswRequest! {
    let cloned = try request.clone(alloc);
    cloned.headers.delete(alloc, MSW_INTENTION_HEADER);
    return cloned;
}

/// Serializes an `MswResponse` to HTTP/1.1 wire format (`HTTP/1.1 <status> <reason>\r\n...`).
pub fn serializeHttp1Response(alloc: std.mem.Allocator, response: *const MswResponse): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, "HTTP/1.1 ");
    try appendUint(alloc, *buf, response.status);
    try buf.append(alloc, ' ');
    const reason = if (response.status_text.len > 0) response.status_text else getHttpStatusMessage(response.status);
    try buf.appendSlice(alloc, reason);
    try buf.appendSlice(alloc, "\r\n");

    const hdr_wire = try response.headers.formatWire(alloc);
    defer alloc.free(hdr_wire);
    try buf.appendSlice(alloc, hdr_wire);

    if (!response.headers.has("content-length") && response.body.len > 0) {
        try buf.appendSlice(alloc, "content-length: ");
        try appendUint(alloc, *buf, response.body.len);
        try buf.appendSlice(alloc, "\r\n");
    }
    try buf.appendSlice(alloc, "\r\n");
    try buf.appendSlice(alloc, response.body);
    return try buf.toOwnedSlice(alloc);
}

/// Summarizes a response body for MSW console logging (truncates long payloads).
pub fn formatResponseBodyPreview(
    alloc: std.mem.Allocator,
    response: *const MswResponse,
    max_len: usize,
): ([]u8)! {
    if (response.is_network_error) {
        return try alloc.dupe(u8, "[network error]");
    }
    if (response.body.len == 0) {
        return try alloc.dupe(u8, "");
    }
    if (response.body.len <= max_len) {
        return try alloc.dupe(u8, response.body);
    }
    let out = try alloc.alloc(u8, max_len + 3);
    std.mem.copyForwards(u8, out[0..max_len], response.body[0..max_len]);
    out[max_len] = '.';
    out[max_len + 1] = '.';
    out[max_len + 2] = '.';
    return out;
}

/// Convenience HTTP status response builders extending `HttpResponse`.
pub fn responseNoContent(alloc: std.mem.Allocator): MswResponse! {
    return try MswResponse.init(alloc, 204, "");
}

pub fn responseCreated(alloc: std.mem.Allocator, json_body: []const u8, location: ([]const u8)?): MswResponse! {
    let res = try HttpResponse.json(alloc, json_body, HttpResponseInit { status: 201 });
    errdefer res.deinit(alloc);
    if (loc := location) {
        if (loc.len > 0) {
            try res.headers.set(alloc, "location", loc);
        }
    }
    return res;
}

pub fn responseAccepted(alloc: std.mem.Allocator, json_body: []const u8): MswResponse! {
    return try HttpResponse.json(alloc, json_body, HttpResponseInit { status: 202 });
}

pub fn responseBadRequest(alloc: std.mem.Allocator, message: []const u8): MswResponse! {
    return try buildJsonErrorResponse(alloc, 400, message);
}

pub fn responseUnauthorized(alloc: std.mem.Allocator, message: []const u8): MswResponse! {
    return try buildJsonErrorResponse(alloc, 401, message);
}

pub fn responseForbidden(alloc: std.mem.Allocator, message: []const u8): MswResponse! {
    return try buildJsonErrorResponse(alloc, 403, message);
}

pub fn responseNotFound(alloc: std.mem.Allocator, message: []const u8): MswResponse! {
    return try buildJsonErrorResponse(alloc, 404, message);
}

pub fn responseInternalServerError(alloc: std.mem.Allocator, message: []const u8): MswResponse! {
    return try buildJsonErrorResponse(alloc, 500, message);
}

fn buildJsonErrorResponse(alloc: std.mem.Allocator, status: u16, message: []const u8): MswResponse! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    defer buf.deinit(alloc);
    try buf.appendSlice(alloc, "{\"error\":");
    try appendJsonEscapedString(alloc, *buf, message);
    try buf.appendSlice(alloc, ",\"status\":");
    try appendUint(alloc, *buf, status);
    try buf.append(alloc, '}');
    return try HttpResponse.json(alloc, buf.items, HttpResponseInit { status: status });
}

/// Builds a standard CORS preflight (`204 No Content`) response with configurable origin/methods/headers.
pub fn responseCorsPreflight(
    alloc: std.mem.Allocator,
    allow_origin: []const u8,
    allow_methods: []const u8,
    allow_headers: []const u8,
    max_age_secs: u64?,
): MswResponse! {
    let res = try MswResponse.init(alloc, 204, "");
    errdefer res.deinit(alloc);
    try res.headers.set(alloc, "access-control-allow-origin", if (allow_origin.len > 0) allow_origin else "*");
    try res.headers.set(alloc, "access-control-allow-methods", if (allow_methods.len > 0) allow_methods else "GET, POST, PUT, PATCH, DELETE, OPTIONS");
    if (allow_headers.len > 0) {
        try res.headers.set(alloc, "access-control-allow-headers", allow_headers);
    }
    if (age := max_age_secs) {
        let age_buf: [24]u8 = undefined;
        const age_str = std.fmt.bufPrint(&age_buf, "{d}", .{ age }) catch "600";
        try res.headers.set(alloc, "access-control-max-age", age_str);
    }
    return res;
}

/// Serialized representation of an `MswResponse` mirroring `core/utils/to-response-init.ts`.
pub struct SerializedResponseInit {
    status: u16 = 200,
    status_text: []u8 = "",
    headers: MswHeaders = MswHeaders.init(),
    body: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.status_text.len > 0) alloc.free(_.status_text);
        if (_.body.len > 0) alloc.free(_.body);
        _.headers.deinit(alloc);
        _.status_text = "";
        _.body = "";
    }
}

/// Extracts `SerializedResponseInit` from an existing `MswResponse`.
/// Mirrors `core/utils/to-response-init.ts`.
pub fn toResponseInit(alloc: std.mem.Allocator, response: *const MswResponse): SerializedResponseInit! {
    let out = SerializedResponseInit {
        status: response.status,
    };
    errdefer out.deinit(alloc);
    if (response.status_text.len > 0) out.status_text = try alloc.dupe(u8, response.status_text);
    if (response.body.len > 0) out.body = try alloc.dupe(u8, response.body);
    out.headers = try response.headers.clone(alloc);
    return out;
}

/// Serializes an `MswRequest` to HTTP/1.1 wire format (`METHOD URL HTTP/1.1\r\n...`).
pub fn serializeHttp1Request(alloc: std.mem.Allocator, request: *const MswRequest): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, request.method);
    try buf.append(alloc, ' ');
    try buf.appendSlice(alloc, request.url);
    try buf.appendSlice(alloc, " HTTP/1.1\r\n");

    const hdr_wire = try request.headers.formatWire(alloc);
    defer alloc.free(hdr_wire);
    try buf.appendSlice(alloc, hdr_wire);

    if (!request.headers.has("content-length") && request.body.len > 0) {
        try buf.appendSlice(alloc, "content-length: ");
        try appendUint(alloc, *buf, request.body.len);
        try buf.appendSlice(alloc, "\r\n");
    }
    try buf.appendSlice(alloc, "\r\n");
    try buf.appendSlice(alloc, request.body);
    return try buf.toOwnedSlice(alloc);
}

/// Parses an HTTP/1.1 wire response (`HTTP/1.1 200 OK\r\n...\r\n\r\nbody`) into `MswResponse`.
pub fn parseHttp1Response(alloc: std.mem.Allocator, raw: []const u8): MswResponse! {
    let hdr_end: usize = 0;
    let body_start: usize = raw.len;
    let i: usize = 0;
    let found_sep: bool = false;
    while (i + 3 < raw.len) : (i += 1) {
        if (raw[i] == '\r' && raw[i + 1] == '\n' && raw[i + 2] == '\r' && raw[i + 3] == '\n') {
            hdr_end = i;
            body_start = i + 4;
            found_sep = true;
            break;
        }
    }
    if (!found_sep) {
        hdr_end = raw.len;
        body_start = raw.len;
    }

    const head = raw[0..hdr_end];
    const body = raw[body_start..];

    // Parse status line
    let line_end: usize = 0;
    while (line_end < head.len && head[line_end] != '\n') : (line_end += 1) {}
    let status_line = head[0..line_end];
    if (status_line.len > 0 && status_line[status_line.len - 1] == '\r') {
        status_line = status_line[0 .. status_line.len - 1];
    }

    // Format: `HTTP/1.1 <status> [reason]`
    let sp1: usize = 0;
    while (sp1 < status_line.len && status_line[sp1] != ' ') : (sp1 += 1) {}
    if (sp1 >= status_line.len) return error.InvalidStatusCode;
    let code_start = sp1 + 1;
    while (code_start < status_line.len && status_line[code_start] == ' ') : (code_start += 1) {}
    let code_end = code_start;
    while (code_end < status_line.len && status_line[code_end] != ' ') : (code_end += 1) {}
    const code_str = status_line[code_start..code_end];
    const status_u16 = std.fmt.parseInt(u16, code_str, 10) catch return error.InvalidStatusCode;

    let res = try MswResponse.init(alloc, status_u16, body);
    errdefer res.deinit(alloc);

    if (code_end + 1 < status_line.len) {
        const reason = trim(status_line[code_end + 1 ..]);
        if (reason.len > 0) {
            try res.setStatusText(alloc, reason);
        }
    }

    if (line_end + 1 < head.len) {
        let parsed_hdrs = try MswHeaders.parseRaw(alloc, head[line_end + 1 ..]);
        res.headers.deinit(alloc);
        res.headers = parsed_hdrs;
    }

    return res;
}

/// Chunked response body observer mirroring `core/utils/internal/observe-response-body-stream.ts`.
pub struct ResponseBodyObserver {
    chunks: std.ArrayListUnmanaged([]u8) = .empty,
    total_bytes: usize = 0,
    is_closed: bool = false,
    is_errored: bool = false,

    pub static fn init(): ResponseBodyObserver {
        return ResponseBodyObserver {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            alloc.free(_.chunks.items[i]);
        }
        _.chunks.deinit(alloc);
        _.total_bytes = 0;
    }

    pub fn pushChunk(*_, alloc: std.mem.Allocator, chunk: []const u8): void! {
        if (_.is_closed || _.is_errored) return error.ConnectionClosed;
        const dup = try alloc.dupe(u8, chunk);
        try _.chunks.append(alloc, dup);
        _.total_bytes += chunk.len;
    }

    pub fn finish(*_) {
        _.is_closed = true;
    }

    pub fn fail(*_) {
        _.is_errored = true;
    }

    pub fn chunkCount(): usize {
        return _.chunks.items.len;
    }

    pub fn collectBytes(alloc: std.mem.Allocator): ([]u8)! {
        let out = try alloc.alloc(u8, _.total_bytes);
        let offset: usize = 0;
        let i: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            const c = _.chunks.items[i];
            std.mem.copyForwards(u8, out[offset .. offset + c.len], c);
            offset += c.len;
        }
        return out;
    }
}

/// Serializes an `MswRequest` into a JSON object mirroring `browser/utils/deserialize-request.ts`.
pub fn serializeRequestToJson(alloc: std.mem.Allocator, request: *const MswRequest): ([]u8)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    try buf.appendSlice(alloc, "{\"method\":");
    try appendJsonEscapedString(alloc, *buf, request.method);
    try buf.appendSlice(alloc, ",\"url\":");
    try appendJsonEscapedString(alloc, *buf, request.url);
    try buf.appendSlice(alloc, ",\"headers\":{");

    let i: usize = 0;
    while (i < request.headers.entries.items.len) : (i += 1) {
        if (i > 0) try buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *buf, request.headers.entries.items[i].name);
        try buf.append(alloc, ':');
        try appendJsonEscapedString(alloc, *buf, request.headers.entries.items[i].value);
    }
    try buf.append(alloc, '}');

    if (request.body.len > 0) {
        try buf.appendSlice(alloc, ",\"body\":");
        try appendJsonEscapedString(alloc, *buf, request.body);
    }
    if (request.destination.len > 0) {
        try buf.appendSlice(alloc, ",\"destination\":");
        try appendJsonEscapedString(alloc, *buf, request.destination);
    }
    try buf.append(alloc, '}');
    return try buf.toOwnedSlice(alloc);
}

/// Applies standard CORS headers onto an existing `MswResponse`.
pub fn applyCorsHeaders(
    alloc: std.mem.Allocator,
    response: *MswResponse,
    origin: []const u8,
    allow_credentials: bool,
): void! {
    try response.headers.set(alloc, "access-control-allow-origin", if (origin.len > 0) origin else "*");
    if (allow_credentials) {
        try response.headers.set(alloc, "access-control-allow-credentials", "true");
    }
}

/// Applies a `Cache-Control` directive onto an existing `MswResponse`.
pub fn applyCacheControl(
    alloc: std.mem.Allocator,
    response: *MswResponse,
    directive: []const u8,
): void! {
    try response.headers.set(alloc, "cache-control", directive);
}

/// Applies a `Set-Cookie` header from an `MswCookie` onto an existing `MswResponse`.
pub fn applyResponseCookie(
    alloc: std.mem.Allocator,
    response: *MswResponse,
    cookie: MswCookie,
): void! {
    const formatted = try cookie.formatSetCookie(alloc);
    defer alloc.free(formatted);
    try response.headers.append(alloc, "set-cookie", formatted);
}

/// Applies standard security headers (`X-Content-Type-Options`, `X-Frame-Options`, `Referrer-Policy`).
pub fn applyDefaultSecurityHeaders(alloc: std.mem.Allocator, response: *MswResponse): void! {
    try response.headers.set(alloc, "x-content-type-options", "nosniff");
    try response.headers.set(alloc, "x-frame-options", "DENY");
    try response.headers.set(alloc, "referrer-policy", "no-referrer");
}

/// Deserializes a JSON request payload produced by `serializeRequestToJson` or
/// MSW's Service Worker `REQUEST` channel message back into an `MswRequest`.
/// Mirrors `src/browser/utils/deserialize-request.ts`.
pub fn deserializeRequestFromJson(alloc: std.mem.Allocator, raw_json: []const u8): MswRequest! {
    const method_opt = try extractJsonStringFieldLocal(alloc, raw_json, "method");
    const method = method_opt ?? return error.InvalidJson;
    defer alloc.free(method);

    const url_opt = try extractJsonStringFieldLocal(alloc, raw_json, "url");
    const url = url_opt ?? return error.InvalidJson;
    defer alloc.free(url);

    let req = try MswRequest.init(alloc, method, url);
    errdefer req.deinit(alloc);

    if (body := try extractJsonStringFieldLocal(alloc, raw_json, "body")) {
        defer alloc.free(body);
        try req.setBody(alloc, body);
    }
    if (dest := try extractJsonStringFieldLocal(alloc, raw_json, "destination")) {
        defer alloc.free(dest);
        try req.setDestination(alloc, dest);
    }
    return req;
}

fn extractJsonStringFieldLocal(alloc: std.mem.Allocator, json_text: []const u8, key: []const u8): ([]u8)?! {
    // Delegate to types.cp helpers via inline scan
    let i: usize = 0;
    while (i < json_text.len && (json_text[i] == ' ' || json_text[i] == '\t' || json_text[i] == '\n' || json_text[i] == '\r')) : (i += 1) {}
    if (i >= json_text.len || json_text[i] != '{') return null;
    i += 1;

    while (i < json_text.len) {
        while (i < json_text.len && (json_text[i] == ' ' || json_text[i] == '\t' || json_text[i] == '\n' || json_text[i] == '\r' || json_text[i] == ',')) : (i += 1) {}
        if (i >= json_text.len || json_text[i] == '}') return null;
        if (json_text[i] != '"') return null;
        const k_start = i + 1;
        i += 1;
        while (i < json_text.len && json_text[i] != '"') {
            if (json_text[i] == '\\') i += 2 else i += 1;
        }
        if (i >= json_text.len) return null;
        const k_slice = json_text[k_start..i];
        i += 1;
        while (i < json_text.len && (json_text[i] == ' ' || json_text[i] == '\t' || json_text[i] == '\n' || json_text[i] == '\r')) : (i += 1) {}
        if (i >= json_text.len || json_text[i] != ':') return null;
        i += 1;
        while (i < json_text.len && (json_text[i] == ' ' || json_text[i] == '\t' || json_text[i] == '\n' || json_text[i] == '\r')) : (i += 1) {}
        if (i >= json_text.len) return null;

        if (json_text[i] == '"') {
            const v_start = i + 1;
            i += 1;
            while (i < json_text.len && json_text[i] != '"') {
                if (json_text[i] == '\\') i += 2 else i += 1;
            }
            if (i >= json_text.len) return null;
            const v_slice = json_text[v_start..i];
            i += 1;
            if (std.mem.eql(u8, k_slice, key)) {
                return try alloc.dupe(u8, v_slice);
            }
        } else if (json_text[i] == '{' || json_text[i] == '[') {
            let depth: usize = 0;
            while (i < json_text.len) {
                if (json_text[i] == '"') {
                    i += 1;
                    while (i < json_text.len && json_text[i] != '"') {
                        if (json_text[i] == '\\') i += 2 else i += 1;
                    }
                    if (i < json_text.len) i += 1;
                    continue;
                }
                if (json_text[i] == '{' || json_text[i] == '[') depth += 1;
                if (json_text[i] == '}' || json_text[i] == ']') {
                    if (depth == 0) break;
                    depth -= 1;
                    if (depth == 0) {
                        i += 1;
                        break;
                    }
                }
                i += 1;
            }
        } else {
            while (i < json_text.len && json_text[i] != ',' && json_text[i] != '}') : (i += 1) {}
        }
    }
    return null;
}

/// Ergonomic JSON object builder for constructing mock `HttpResponse.json()` payloads
/// without hand-escaping strings.
pub struct JsonObjectBuilder {
    buf: std.ArrayListUnmanaged(u8) = .empty,
    field_count: usize = 0,
    closed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): JsonObjectBuilder! {
        let b = JsonObjectBuilder {};
        try b.buf.append(alloc, '{');
        return b;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn addString(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): (*JsonObjectBuilder)! {
        if (_.field_count > 0) try _.buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *_.buf, key);
        try _.buf.append(alloc, ':');
        try appendJsonEscapedString(alloc, *_.buf, val);
        _.field_count += 1;
        return _;
    }

    pub fn addUint(*_, alloc: std.mem.Allocator, key: []const u8, val: u64): (*JsonObjectBuilder)! {
        if (_.field_count > 0) try _.buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *_.buf, key);
        try _.buf.append(alloc, ':');
        try appendUint(alloc, *_.buf, val);
        _.field_count += 1;
        return _;
    }

    pub fn addBool(*_, alloc: std.mem.Allocator, key: []const u8, val: bool): (*JsonObjectBuilder)! {
        if (_.field_count > 0) try _.buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *_.buf, key);
        try _.buf.append(alloc, ':');
        try _.buf.appendSlice(alloc, if (val) "true" else "false");
        _.field_count += 1;
        return _;
    }

    pub fn addNull(*_, alloc: std.mem.Allocator, key: []const u8): (*JsonObjectBuilder)! {
        if (_.field_count > 0) try _.buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *_.buf, key);
        try _.buf.appendSlice(alloc, ":null");
        _.field_count += 1;
        return _;
    }

    pub fn addRaw(*_, alloc: std.mem.Allocator, key: []const u8, raw_json: []const u8): (*JsonObjectBuilder)! {
        if (_.field_count > 0) try _.buf.append(alloc, ',');
        try appendJsonEscapedString(alloc, *_.buf, key);
        try _.buf.append(alloc, ':');
        try _.buf.appendSlice(alloc, raw_json);
        _.field_count += 1;
        return _;
    }

    pub fn finish(*_, alloc: std.mem.Allocator): ([]u8)! {
        if (!_.closed) {
            try _.buf.append(alloc, '}');
            _.closed = true;
        }
        return try alloc.dupe(u8, _.buf.items);
    }

    pub fn intoResponse(*_, alloc: std.mem.Allocator, init_opt: HttpResponseInit?): MswResponse! {
        const json_str = try _.finish(alloc);
        defer alloc.free(json_str);
        return try HttpResponse.json(alloc, json_str, init_opt);
    }
}
