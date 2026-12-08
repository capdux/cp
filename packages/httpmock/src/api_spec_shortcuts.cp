// packages/httpmock/src/api_spec_shortcuts.cp
// Expressive HTTP convenience matchers & response presets complementing When & Then:
// content negotiation, auth headers, CORS, cache control, RFC 7807 Problem Details,
// SSE event streams, rate-limit headers, and common API assertions.
// Mirrors the full ergonomic surface of crates.io/httpmock@0.9.0 src/api/spec.rs.
const std = @import("std");
import { Method, HttpMockRequest } from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { When } from "./api_spec_when.cp";
import { Then } from "./api_spec_then.cp";
import { encodeBase64Alloc } from "./common_static_mock.cp";

// ============================================================================
// When Convenience Presets
// ============================================================================

/// Configure `When` to match an HTTP `GET` request to `path`.
pub fn whenGet(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.GET);
    return try w.path(path);
}

/// Configure `When` to match an HTTP `POST` request to `path`.
pub fn whenPost(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.POST);
    return try w.path(path);
}

/// Configure `When` to match an HTTP `PUT` request to `path`.
pub fn whenPut(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.PUT);
    return try w.path(path);
}

/// Configure `When` to match an HTTP `PATCH` request to `path`.
pub fn whenPatch(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.PATCH);
    return try w.path(path);
}

/// Configure `When` to match an HTTP `DELETE` request to `path`.
pub fn whenDelete(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.DELETE);
    return try w.path(path);
}

/// Configure `When` to match `HEAD` request to `path`.
pub fn whenHead(w: *When, path: []const u8): (*When)! {
    * = try w.method(Method.HEAD);
    return try w.path(path);
}

/// Configure `When` to match `OPTIONS` CORS preflight request to `path`.
pub fn whenCorsPreflight(
    w: *When,
    path: []const u8,
    origin: []const u8,
    request_method: []const u8,
): (*When)! {
    * = try w.method(Method.OPTIONS);
    * = try w.path(path);
    * = try w.header("origin", origin);
    return try w.header("access-control-request-method", request_method);
}

/// Require `Content-Type` header to include `application/json`.
pub fn whenJsonContentType(w: *When): (*When)! {
    return try w.headerIncludes("content-type", "application/json");
}

/// Require `Content-Type` header to include `application/x-www-form-urlencoded`.
pub fn whenFormContentType(w: *When): (*When)! {
    return try w.headerIncludes("content-type", "application/x-www-form-urlencoded");
}

/// Require `Accept` header to include `application/json`.
pub fn whenAcceptsJson(w: *When): (*When)! {
    return try w.headerIncludes("accept", "application/json");
}

/// Require HTTP Basic Authentication (`Authorization: Basic <base64(user:pass)>`).
pub fn whenBasicAuth(w: *When, username: []const u8, password: []const u8): (*When)! {
    const raw = try std.fmt.allocPrint(w.alloc, "{s}:{s}", .{ username, password });
    defer w.alloc.free(raw);
    const b64 = try encodeBase64Alloc(w.alloc, raw);
    defer w.alloc.free(b64);
    const hdr = try std.fmt.allocPrint(w.alloc, "Basic {s}", .{b64});
    defer w.alloc.free(hdr);
    return try w.header("authorization", hdr);
}

/// Require `Authorization: Bearer <token>`.
pub fn whenBearerAuth(w: *When, token: []const u8): (*When)! {
    return try w.authorizationBearer(token);
}

/// Require an API key header (e.g. `X-API-Key`).
pub fn whenApiKey(w: *When, header_name: []const u8, api_key: []const u8): (*When)! {
    return try w.header(header_name, api_key);
}

/// Require `User-Agent` header containing `substring`.
pub fn whenUserAgentIncludes(w: *When, substring: []const u8): (*When)! {
    return try w.headerIncludes("user-agent", substring);
}

/// Require `Origin` header matching `origin`.
pub fn whenOrigin(w: *When, origin: []const u8): (*When)! {
    return try w.header("origin", origin);
}

/// Require `Referer` header starting with `prefix`.
pub fn whenRefererPrefix(w: *When, prefix: []const u8): (*When)! {
    return try w.headerPrefix("referer", prefix);
}

/// Require `If-None-Match` ETag header.
pub fn whenIfNoneMatch(w: *When, etag: []const u8): (*When)! {
    return try w.header("if-none-match", etag);
}

/// Require `X-Request-Id` header to be present.
pub fn whenHasRequestId(w: *When): (*When)! {
    return try w.headerExists("x-request-id");
}

/// Require `host` and `port` together.
pub fn whenHostAndPort(w: *When, host: []const u8, port: u16): (*When)! {
    * = try w.host(host);
    return w.port(port);
}

/// Require an empty request body.
pub fn whenBodyEmpty(w: *When): (*When)! {
    return try w.body("");
}

/// Require a non-empty request body.
pub fn whenBodyNonEmpty(w: *When): (*When)! {
    return try w.bodyNot("");
}

// ============================================================================
// Then Response Presets
// ============================================================================

/// Configure a `200 OK` JSON response.
pub fn thenJsonOk(t: *Then, json_str: []const u8): (*Then)! {
    * = t.ok();
    return try t.jsonBodyStr(json_str);
}

/// Configure a `201 Created` JSON response with optional `Location` header.
pub fn thenJsonCreated(t: *Then, json_str: []const u8, location: ([]const u8)?): (*Then)! {
    * = t.created();
    if (loc := location) {
        * = try t.header("location", loc);
    }
    return try t.jsonBodyStr(json_str);
}

/// Configure an RFC 7807 `application/problem+json` error response.
pub fn thenProblemJson(
    t: *Then,
    status: u16,
    title: []const u8,
    detail: []const u8,
): (*Then)! {
    * = t.status(status);
    * = try t.contentType("application/problem+json");
    const body = try std.fmt.allocPrint(
        t.alloc,
        "{{\"status\":{d},\"title\":\"{s}\",\"detail\":\"{s}\"}}",
        .{ status, title, detail },
    );
    defer t.alloc.free(body);
    return try t.body(body);
}

/// Add permissive CORS headers (`Access-Control-Allow-Origin`, `Methods`, `Headers`).
pub fn thenCorsHeaders(
    t: *Then,
    allow_origin: []const u8,
    allow_methods: []const u8,
    allow_headers: []const u8,
): (*Then)! {
    * = try t.header("access-control-allow-origin", allow_origin);
    * = try t.header("access-control-allow-methods", allow_methods);
    return try t.header("access-control-allow-headers", allow_headers);
}

/// Add standard `Cache-Control` and optional `ETag` headers.
pub fn thenCacheHeaders(
    t: *Then,
    cache_control: []const u8,
    etag: ([]const u8)?,
): (*Then)! {
    * = try t.header("cache-control", cache_control);
    if (et := etag) {
        * = try t.header("etag", et);
    }
    return t;
}

/// Add rate-limit response headers (`X-RateLimit-Limit`, `Remaining`, `Reset`) and optional `Retry-After`.
pub fn thenRateLimitHeaders(
    t: *Then,
    limit: u64,
    remaining: u64,
    reset_epoch: u64,
    retry_after_secs: u64?,
): (*Then)! {
    const l_s = try std.fmt.allocPrint(t.alloc, "{d}", .{limit});
    defer t.alloc.free(l_s);
    const r_s = try std.fmt.allocPrint(t.alloc, "{d}", .{remaining});
    defer t.alloc.free(r_s);
    const e_s = try std.fmt.allocPrint(t.alloc, "{d}", .{reset_epoch});
    defer t.alloc.free(e_s);

    * = try t.header("x-ratelimit-limit", l_s);
    * = try t.header("x-ratelimit-remaining", r_s);
    * = try t.header("x-ratelimit-reset", e_s);
    if (ra := retry_after_secs) {
        const ra_s = try std.fmt.allocPrint(t.alloc, "{d}", .{ra});
        defer t.alloc.free(ra_s);
        * = try t.header("retry-after", ra_s);
    }
    return t;
}

/// Configure a `429 Too Many Requests` rate-limited JSON response.
pub fn thenRateLimited(t: *Then, retry_after_secs: u64): (*Then)! {
    * = t.tooManyRequests();
    * = try thenRateLimitHeaders(t, 60, 0, 0, retry_after_secs);
    return try t.jsonBodyStr("{\"error\":\"rate_limit_exceeded\"}");
}

/// Configure a `Set-Cookie` header with attributes (`Path`, `HttpOnly`, `Secure`, `SameSite`, `Max-Age`).
pub fn thenSetCookieWithAttrs(
    t: *Then,
    name: []const u8,
    value: []const u8,
    path: ([]const u8)?,
    http_only: bool,
    secure: bool,
    same_site: ([]const u8)?,
    max_age: i64?,
): (*Then)! {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    defer buf.deinit(t.alloc);
    try buf.appendSlice(t.alloc, name);
    try buf.append(t.alloc, '=');
    try buf.appendSlice(t.alloc, value);
    if (p := path) {
        try buf.appendSlice(t.alloc, "; Path=");
        try buf.appendSlice(t.alloc, p);
    }
    if (ma := max_age) {
        const s = try std.fmt.allocPrint(t.alloc, "; Max-Age={d}", .{ma});
        defer t.alloc.free(s);
        try buf.appendSlice(t.alloc, s);
    }
    if (ss := same_site) {
        try buf.appendSlice(t.alloc, "; SameSite=");
        try buf.appendSlice(t.alloc, ss);
    }
    if (secure) try buf.appendSlice(t.alloc, "; Secure");
    if (http_only) try buf.appendSlice(t.alloc, "; HttpOnly");
    return try t.header("set-cookie", buf.items);
}

/// Configure a Server-Sent Events (`text/event-stream`) response with a single formatted SSE event.
pub fn thenSseEvent(
    t: *Then,
    event_name: ([]const u8)?,
    event_id: ([]const u8)?,
    data: []const u8,
): (*Then)! {
    * = t.ok();
    * = try t.contentType("text/event-stream");
    * = try t.header("cache-control", "no-cache");

    let buf: std.ArrayListUnmanaged(u8) = .empty;
    defer buf.deinit(t.alloc);
    if (id := event_id) {
        try buf.appendSlice(t.alloc, "id: ");
        try buf.appendSlice(t.alloc, id);
        try buf.append(t.alloc, '\n');
    }
    if (ev := event_name) {
        try buf.appendSlice(t.alloc, "event: ");
        try buf.appendSlice(t.alloc, ev);
        try buf.append(t.alloc, '\n');
    }
    try buf.appendSlice(t.alloc, "data: ");
    try buf.appendSlice(t.alloc, data);
    try buf.appendSlice(t.alloc, "\n\n");
    return try t.body(buf.items);
}
