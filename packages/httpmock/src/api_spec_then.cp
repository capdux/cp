// packages/httpmock/src/api_spec_then.cp
// Fluent `Then` response specification builder for httpmock mocks.
// Mirrors crates.io/httpmock@0.9.0 src/api/spec.rs (`Then`).
const std = @import("std");
import {
    HttpMockBytes,
    KeyValuePair,
    MockServerHttpResponse,
    ResponseCallbackFn,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";

/// Fluent HTTP response specification builder mirroring `httpmock::Then`.
pub struct Then {
    alloc: std.mem.Allocator,
    response: MockServerHttpResponse,

    pub static fn init(alloc: std.mem.Allocator): Then {
        return Then {
            alloc: alloc,
            response: MockServerHttpResponse.init(),
        };
    }

    pub fn deinit(*_) {
        _.response.deinit(_.alloc);
    }

    /// Set the HTTP response status code (e.g., `200`, `201`, `404`, `500`).
    pub fn status(*_, code: u16): *Then {
        _.response.status = code;
        return _;
    }

    /// Convenience status setters.
    pub fn ok(*_): *Then {
        return _.status(200);
    }

    pub fn created(*_): *Then {
        return _.status(201);
    }

    pub fn accepted(*_): *Then {
        return _.status(202);
    }

    pub fn noContent(*_): *Then {
        return _.status(204);
    }

    pub fn badRequest(*_): *Then {
        return _.status(400);
    }

    pub fn unauthorized(*_): *Then {
        return _.status(401);
    }

    pub fn forbidden(*_): *Then {
        return _.status(403);
    }

    pub fn notFound(*_): *Then {
        return _.status(404);
    }

    pub fn conflict(*_): *Then {
        return _.status(409);
    }

    pub fn tooManyRequests(*_): *Then {
        return _.status(429);
    }

    pub fn internalServerError(*_): *Then {
        return _.status(500);
    }

    pub fn badGateway(*_): *Then {
        return _.status(502);
    }

    pub fn serviceUnavailable(*_): *Then {
        return _.status(503);
    }

    /// Add a response header `(name, value)`.
    pub fn header(*_, name: []const u8, value: []const u8): (*Then)! {
        try _.response.headers.append(_.alloc, try KeyValuePair.init(_.alloc, name, value));
        return _;
    }

    /// Set the `content-type` header.
    pub fn contentType(*_, mime: []const u8): (*Then)! {
        return try _.header("content-type", mime);
    }

    /// Set a `Set-Cookie` header.
    pub fn cookie(*_, name: []const u8, value: []const u8): (*Then)! {
        const pair = try std.fmt.allocPrint(_.alloc, "{s}={s}", .{ name, value });
        defer { unsafe { _.alloc.free(pair); } }
        return try _.header("set-cookie", pair);
    }

    /// Configure a 302 redirect response to `location`.
    pub fn redirect(*_, location: []const u8): (*Then)! {
        * = _.status(302);
        return try _.header("location", location);
    }

    /// Configure a permanent 301 redirect response to `location`.
    pub fn redirectPermanent(*_, location: []const u8): (*Then)! {
        * = _.status(301);
        return try _.header("location", location);
    }

    /// Set raw/text response body bytes.
    pub fn body(*_, data: []const u8): (*Then)! {
        const nb = try HttpMockBytes.fromSlice(_.alloc, data);
        if (_.response.body != null) _.response.body.?.deinit(_.alloc);
        _.response.body = nb;
        return _;
    }

    /// Set UTF-8 text response body with `content-type: text/plain; charset=utf-8`.
    pub fn text(*_, data: []const u8): (*Then)! {
        * = try _.contentType("text/plain; charset=utf-8");
        return try _.body(data);
    }

    /// Set HTML response body with `content-type: text/html; charset=utf-8`.
    pub fn html(*_, data: []const u8): (*Then)! {
        * = try _.contentType("text/html; charset=utf-8");
        return try _.body(data);
    }

    /// Set JSON response body from a JSON string (validated) and `content-type: application/json`.
    pub fn jsonBodyStr(*_, json_str: []const u8): (*Then)! {
        let parsed = try JsonValue.parse(_.alloc, json_str);
        defer parsed.deinit(_.alloc);
        * = try _.contentType("application/json");
        return try _.body(json_str);
    }

    /// Set JSON response body from a `JsonValue` and `content-type: application/json`.
    pub fn jsonBody(*_, val: *const JsonValue): (*Then)! {
        const serialized = try val.stringify(_.alloc);
        defer { unsafe { _.alloc.free(serialized); } }
        * = try _.contentType("application/json");
        return try _.body(serialized);
    }

    /// Simulate network/server latency in milliseconds.
    pub fn delayMs(*_, ms: u64): *Then {
        _.response.delay_ms = ms;
        return _;
    }

    /// Simulate network/server latency in seconds.
    pub fn delaySecs(*_, secs: u64): *Then {
        _.response.delay_ms = secs * 1000;
        return _;
    }

    /// Register a dynamic response callback invoked per matching request.
    pub fn respondWith(*_, cb: ResponseCallbackFn): *Then {
        _.response.respond_with = cb;
        return _;
    }

    /// Consume the builder and return the owned `MockServerHttpResponse`.
    pub fn build(*_): MockServerHttpResponse {
        const out = _.response;
        _.response = MockServerHttpResponse.init();
        return out;
    }
}
