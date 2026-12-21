// HTTP client abstraction, request/response types, and deterministic mock transport for yup-oauth2

const std = @import("std");
import { eqIgnoreCase, startsWith } from "cap:ascii";
import { OAuthErr, SendError } from "./error.cp";

/// HTTP request method used by OAuth2 flows.
pub enum HttpMethod: u8 {
    Get, Post, Put, Delete,

    fn asStr(): []const u8 {
        return switch (_) { .Get => "GET", .Post => "POST", .Put => "PUT", .Delete => "DELETE" };
    }
}

/// Owned HTTP header key-value pair.
pub struct HttpHeader {
    name: []u8 = [],
    value: []u8 = [],

    static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8): HttpHeader! {
        const n = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(n); } }
        return HttpHeader{ name: n, value: unsafe { alloc.dupe(u8, value) }? };
    }

    fn clone(alloc: std.mem.Allocator): HttpHeader! { return HttpHeader.init(alloc, _.name, _.value); }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = [];
        _.value = [];
    }
}

/// Outgoing HTTP request constructed by OAuth2 flows.
pub struct HttpRequest {
    method: HttpMethod = .Get,
    uri: []u8 = [],
    headers: std.ArrayList(HttpHeader) = std.ArrayList(HttpHeader).empty,
    body: []u8 = [],

    static fn get(alloc: std.mem.Allocator, uri: []const u8): HttpRequest! {
        return HttpRequest{ method: .Get, uri: unsafe { alloc.dupe(u8, uri) }? };
    }

    static fn post(alloc: std.mem.Allocator, uri: []const u8, body: []const u8): HttpRequest! {
        const u = unsafe { alloc.dupe(u8, uri) }?;
        errdefer { unsafe { alloc.free(u); } }
        return HttpRequest{ method: .Post, uri: u, body: unsafe { alloc.dupe(u8, body) }? };
    }

    static fn postForm(alloc: std.mem.Allocator, uri: []const u8, form_body: []const u8): HttpRequest! {
        let req = HttpRequest.post(alloc, uri, form_body)?;
        errdefer req.deinit(alloc);
        req.addHeader(alloc, "Content-Type", "application/x-www-form-urlencoded")?;
        return req;
    }

    static fn postJson(alloc: std.mem.Allocator, uri: []const u8, json_body: []const u8): HttpRequest! {
        let req = HttpRequest.post(alloc, uri, json_body)?;
        errdefer req.deinit(alloc);
        req.addHeader(alloc, "Content-Type", "application/json; charset=utf-8")?;
        return req;
    }

    fn addHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): ! {
        let hdr = HttpHeader.init(alloc, name, value)?;
        errdefer hdr.deinit(alloc);
        _.headers.append(alloc, hdr)?;
    }

    fn withBearerAuth(*_, alloc: std.mem.Allocator, token: []const u8): ! {
        const val = std.fmt.allocPrint(alloc, "Bearer {s}", .{token})?;
        defer { unsafe { alloc.free(val); } }
        _.addHeader(alloc, "Authorization", val)?;
    }

    fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    fn clone(alloc: std.mem.Allocator): HttpRequest! {
        let out = HttpRequest{
            method: _.method,
            uri: unsafe { alloc.dupe(u8, _.uri) }?,
            body: if (_.body.len > 0) unsafe { alloc.dupe(u8, _.body) }? else [],
        };
        errdefer out.deinit(alloc);
        for (h of _.headers.items) out.headers.append(alloc, h.clone(alloc)?)?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.uri.len > 0) unsafe { alloc.free(_.uri); }
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        _.uri = [];
        _.body = [];
    }
}

/// Incoming HTTP response returned to OAuth2 flows.
pub struct HttpResponse {
    status: u16 = 200,
    headers: std.ArrayList(HttpHeader) = std.ArrayList(HttpHeader).empty,
    body: []u8 = [],

    static fn init(alloc: std.mem.Allocator, status: u16, body: []const u8): HttpResponse! {
        return HttpResponse{ status: status, body: unsafe { alloc.dupe(u8, body) }? };
    }

    fn addHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): ! {
        let hdr = HttpHeader.init(alloc, name, value)?;
        errdefer hdr.deinit(alloc);
        _.headers.append(alloc, hdr)?;
    }

    fn isSuccess(): bool { return _.status >= 200 && _.status < 300; }

    fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    fn clone(alloc: std.mem.Allocator): HttpResponse! {
        let out = HttpResponse{ status: _.status, body: if (_.body.len > 0) unsafe { alloc.dupe(u8, _.body) }? else [] };
        errdefer out.deinit(alloc);
        for (h of _.headers.items) out.headers.append(alloc, h.clone(alloc)?)?;
        return out;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit(alloc);
        _.body = [];
    }
}

/// A queued mock HTTP response matched by optional URI prefix.
pub struct MockRoute {
    uri_prefix: []u8 = [],
    status: u16 = 200,
    body: []u8 = [],
    consumed: bool = false,
    repeatable: bool = false,
    simulate_timeout: bool = false,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.uri_prefix.len > 0) unsafe { alloc.free(_.uri_prefix); }
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        _.uri_prefix = [];
        _.body = [];
    }
}

/// Deterministic in-memory mock HTTP transport that records requests and serves queued responses.
pub struct MockHttpClient {
    routes: std.ArrayList(MockRoute) = std.ArrayList(MockRoute).empty,
    recorded_requests: std.ArrayList(HttpRequest) = std.ArrayList(HttpRequest).empty,

    static fn init(): MockHttpClient { return MockHttpClient{}; }

    fn enqueue(*_, alloc: std.mem.Allocator, uri_prefix: []const u8, status: u16, body: []const u8, repeatable: bool, timeout: bool): ! {
        const p = unsafe { alloc.dupe(u8, uri_prefix) }?;
        errdefer { unsafe { alloc.free(p); } }
        const b: []u8 = if (body.len > 0) unsafe { alloc.dupe(u8, body) }? else unsafe { alloc.alloc(u8, 0) }?;
        errdefer if (b.len > 0) unsafe { alloc.free(b); }
        _.routes.append(alloc, MockRoute{ uri_prefix: p, status: status, body: b, repeatable: repeatable, simulate_timeout: timeout })?;
    }

    fn enqueueResponse(*_, alloc: std.mem.Allocator, uri_prefix: []const u8, status: u16, body: []const u8): ! {
        return _.enqueue(alloc, uri_prefix, status, body, false, false);
    }

    fn enqueueRepeatable(*_, alloc: std.mem.Allocator, uri_prefix: []const u8, status: u16, body: []const u8): ! {
        return _.enqueue(alloc, uri_prefix, status, body, true, false);
    }

    fn enqueueTimeout(*_, alloc: std.mem.Allocator, uri_prefix: []const u8): ! {
        return _.enqueue(alloc, uri_prefix, 0, "", false, true);
    }

    fn requestCount(): usize { return _.recorded_requests.items.len; }

    fn lastRequest(): HttpRequest? {
        if (_.recorded_requests.items.len == 0) return null;
        return _.recorded_requests.items[_.recorded_requests.items.len - 1];
    }

    fn send(*_, alloc: std.mem.Allocator, req: HttpRequest): HttpResponse! {
        _.recorded_requests.append(alloc, req.clone(alloc)?)?;
        for (*route of _.routes.items) {
            if (route.consumed && !route.repeatable) continue;
            if (route.uri_prefix.len == 0 || startsWith(req.uri, route.uri_prefix)) {
                if (!route.repeatable) route.consumed = true;
                if (route.simulate_timeout) return OAuthErr.HttpClientError;
                return HttpResponse.init(alloc, route.status, route.body);
            }
        }
        return OAuthErr.HttpError;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.routes.items) r.deinit(alloc);
        _.routes.deinit(alloc);
        for (*req of _.recorded_requests.items) req.deinit(alloc);
        _.recorded_requests.deinit(alloc);
    }
}

/// Configurable HTTP client used across all yup-oauth2 flows.
pub struct HttpClient {
    timeout_ms: u64? = null,
    user_agent: []const u8 = "yup-oauth2/12.1.2 (cp)",
    mock: *MockHttpClient? = null,
    last_send_error: SendError? = null,

    static fn initDefault(): HttpClient { return HttpClient{}; }
    static fn withMock(mock: *MockHttpClient): HttpClient { return HttpClient{ mock: mock }; }

    fn setTimeoutMs(*_, timeout_ms: u64) { _.timeout_ms = timeout_ms; }

    fn withTimeout(*_, timeout_ms: u64): HttpClient {
        _.timeout_ms = timeout_ms;
        return _;
    }

    fn get(*_, alloc: std.mem.Allocator, uri: []const u8): HttpResponse! {
        let req = HttpRequest.get(alloc, uri)?;
        defer req.deinit(alloc);
        return _.send(alloc, req);
    }

    fn send(*_, alloc: std.mem.Allocator, req: HttpRequest): HttpResponse! {
        if (req.uri.len == 0) return OAuthErr.HttpClientError;
        if (m := _.mock) return m.send(alloc, req);
        return OAuthErr.HttpError;
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (e := _.last_send_error) { let tmp = e; tmp.deinit(alloc); _.last_send_error = null; }
    }
}

/// Default HTTP client builder matching upstream `DefaultHyperClientBuilder`.
pub struct DefaultHyperClientBuilder {
    timeout_ms: u64? = null,

    static fn init(): DefaultHyperClientBuilder { return DefaultHyperClientBuilder{}; }
    fn withTimeout(*_, timeout_ms: u64): DefaultHyperClientBuilder { _.timeout_ms = timeout_ms; return _; }
    fn buildHttpClient(): HttpClient { return HttpClient{ timeout_ms: _.timeout_ms }; }
}

/// Custom HTTP client builder wrapping a pre-configured `HttpClient`.
pub struct CustomHyperClientBuilder {
    client: HttpClient = HttpClient.initDefault(),
    timeout_ms: u64? = null,

    static fn fromClient(client: HttpClient): CustomHyperClientBuilder {
        return CustomHyperClientBuilder{ client: client, timeout_ms: client.timeout_ms };
    }

    fn withTimeout(*_, timeout_ms: u64): CustomHyperClientBuilder {
        _.timeout_ms = timeout_ms;
        _.client.timeout_ms = timeout_ms;
        return _;
    }

    fn buildHttpClient(): HttpClient {
        let c = _.client;
        if (t := _.timeout_ms) c.timeout_ms = t;
        return c;
    }
}
