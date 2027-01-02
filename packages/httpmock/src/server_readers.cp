// packages/httpmock/src/server_readers.cp
// Request field readers and expectation extractors for httpmock matchers.
// Mirrors crates.io/httpmock@0.9.0 src/server/matchers/readers.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import { HttpMockRequest, HttpMockBytes, KeyValuePair } from "./common_types.cp";
import { JsonValue } from "./common_util.cp";

/// Extracted key-value slice wrapper owning temporary allocations when parsed on demand
/// (e.g. query parameters, cookies, x-www-form-urlencoded tuples).
pub struct ExtractedKvList {
    items: ManagedVec<KeyValuePair> = ManagedVec<KeyValuePair>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*kv of _.items.items) kv.deinit(alloc);
        _.items.deinit();
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn slice(): []const KeyValuePair {
        return _.items.items;
    }
}

/// Read the request scheme (`http` / `https`), if present.
pub fn readRequestScheme(req: *const HttpMockRequest): ([]const u8)? {
    return req.scheme();
}

/// Read the request host (from URI authority or `Host` header), if present.
pub fn readRequestHost(req: *const HttpMockRequest): ([]const u8)? {
    return req.host();
}

/// Read the request port (from URI authority, `Host` header, or default scheme port).
pub fn readRequestPort(req: *const HttpMockRequest): u16? {
    return req.port();
}

/// Read the HTTP method string (e.g. `"GET"`, `"POST"`).
pub fn readRequestMethod(req: *const HttpMockRequest): []const u8 {
    return req.methodStr();
}

/// Read the request path (defaults to `"/"`).
pub fn readRequestPath(req: *const HttpMockRequest): []const u8 {
    return req.path();
}

/// Read the request raw body bytes.
pub fn readRequestBody(req: *const HttpMockRequest): *const HttpMockBytes {
    return &req.body;
}

/// Read the request body parsed as JSON, or `null` if body is empty or invalid JSON.
pub fn readRequestJsonBody(alloc: std.mem.Allocator, req: *const HttpMockRequest): JsonValue? {
    const raw = req.bodyBytes();
    if (raw.len == 0) return null;
    return JsonValue.parse(alloc, raw) catch null;
}

/// Extract all HTTP headers from the request as owned `(name, value)` pairs.
pub fn readRequestHeaders(alloc: std.mem.Allocator, req: *const HttpMockRequest): ExtractedKvList! {
    let out = ExtractedKvList {};
    errdefer out.deinit(alloc);
    for (h of req.headers.items) {
        try out.items.push(try h.clone(alloc));
    }
    return out;
}

/// Extract all query parameters from the request URI.
pub fn readRequestQueryParams(alloc: std.mem.Allocator, req: *const HttpMockRequest): ExtractedKvList! {
    let list = try req.queryParams(alloc);
    return ExtractedKvList { items: list };
}

/// Extract all cookies from `Cookie` request headers.
pub fn readRequestCookies(alloc: std.mem.Allocator, req: *const HttpMockRequest): ExtractedKvList! {
    let list = try req.cookies(alloc);
    return ExtractedKvList { items: list };
}

/// Extract all `application/x-www-form-urlencoded` body tuples.
pub fn readRequestFormTuples(alloc: std.mem.Allocator, req: *const HttpMockRequest): ExtractedKvList! {
    let list = try req.formUrlencodedTuples(alloc);
    return ExtractedKvList { items: list };
}

/// Format a `u16` port to decimal string for mismatch reporting.
pub fn formatU16(alloc: std.mem.Allocator, v: u16?): []u8! {
    if (n := v) {
        return try std.fmt.allocPrint(alloc, "{d}", .{n});
    }
    return try unsafe { alloc.dupe(u8, "<none>") };
}

/// Format an optional string for mismatch reporting.
pub fn formatOptStr(alloc: std.mem.Allocator, v: ([]const u8)?): []u8! {
    if (s := v) {
        return try unsafe { alloc.dupe(u8, s) };
    }
    return try unsafe { alloc.dupe(u8, "<none>") };
}

/// Format `HttpMockBytes` to UTF-8 lossy or hex representation for mismatch reporting.
pub fn formatBytesForMismatch(alloc: std.mem.Allocator, b: *const HttpMockBytes): []u8! {
    if (b.isUtf8()) {
        return try unsafe { alloc.dupe(u8, b.asSlice()) };
    }
    return try b.toHexString(alloc);
}
