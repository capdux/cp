const std = @import("std");
import {
    Http2WrapperError,
    isRequestPseudoHeader,
    validateHeaderName,
    validateHeaderValue,
    calculateServerName,
    parseHttpUrl,
    HeaderEntry,
    HeaderMap,
    Http2Agent,
    AgentOptions,
    SessionConnectOptions,
    RequestOptions,
    ClientRequest,
    request,
    get,
    ProtocolKind,
    ResolveProtocolResult,
    AutoRequestOptions,
    AutoResolver,
    ProxyOptions,
    ProxyConnectResponse,
    HttpOverHttp2,
    createHttpsOverHttp2,
    Http2OverHttp,
    Http2OverHttp2,
    ParsedUrl,
} from "../../packages/http2-wrapper/src/index.cp";

fn mockAlpnProbe(
    host: []const u8,
    port: u16,
    servername: []const u8,
    alpn_protocols: []const []const u8,
): Http2WrapperError!ResolveProtocolResult {
    * = port;
    * = servername;
    * = alpn_protocols;
    if (std.mem.eql(u8, host, "h1.example.com")) {
        return ResolveProtocolResult{ alpn_protocol: "http/1.1" };
    }
    if (std.mem.eql(u8, host, "timeout.example.com")) {
        return ResolveProtocolResult{ alpn_protocol: "http/1.1", timeout: true };
    }
    return ResolveProtocolResult{ alpn_protocol: "h2" };
}

fn mockProxyConnect(
    proxy_url: ParsedUrl,
    target_authority: []const u8,
    headers: HeaderMap,
): Http2WrapperError!ProxyConnectResponse {
    * = proxy_url;
    * = headers;
    if (std.mem.startsWith(u8, target_authority, "blocked.example.com")) {
        return ProxyConnectResponse{ status_code: 403, status_message: "Forbidden" };
    }
    return ProxyConnectResponse{ status_code: 200, status_message: "Connection Established" };
}

fn testUtilsAndHeaders(alloc: std.mem.Allocator): !void {
    try std.testing.expect(isRequestPseudoHeader(":method"));
    try std.testing.expect(isRequestPseudoHeader(":authority"));
    try std.testing.expect(!isRequestPseudoHeader(":status"));

    try validateHeaderName("x-custom-header");
    try validateHeaderName(":path");
    try std.testing.expectError(Http2WrapperError.ErrInvalidHttpToken, validateHeaderName("bad header"));

    try validateHeaderValue("x-test", "ok-value");
    try std.testing.expectError(Http2WrapperError.ErrInvalidChar, validateHeaderValue("x-test", "bad\r\nvalue"));

    try std.testing.expectEqualStrings("example.com", calculateServerName("example.com:443"));
    try std.testing.expectEqualStrings("", calculateServerName("127.0.0.1:8443"));
    try std.testing.expectEqualStrings("", calculateServerName("[::1]:443"));

    const u = try parseHttpUrl("https://user:pass@api.example.com:8443/v1/items?a=1");
    try std.testing.expectEqualStrings("https:", u.protocol);
    try std.testing.expectEqualStrings("user", u.username);
    try std.testing.expectEqualStrings("pass", u.password);
    try std.testing.expectEqualStrings("api.example.com", u.hostname);
    try std.testing.expectEqual(@as(u16, 8443), u.port);
    try std.testing.expectEqualStrings("/v1/items?a=1", u.path);

    let hm = HeaderMap{};
    defer hm.deinit(alloc);
    try hm.set(alloc, "Content-Type", "application/json");
    try std.testing.expect(hm.has("content-type"));
    try std.testing.expectEqualStrings("application/json", hm.get("CONTENT-TYPE").?);
    try std.testing.expect(hm.remove(alloc, "content-type"));
    try std.testing.expect(!hm.has("content-type"));
}

fn testAgentAndClientRequest(alloc: std.mem.Allocator): !void {
    let agent = Http2Agent.init(AgentOptions{ max_sessions: 4, max_empty_sessions: 2 });
    defer agent.deinit(alloc);

    // Multiplexing on same origin reuses single H2 session
    let req1 = try get(alloc, "https://api.example.com/users", RequestOptions{}, &agent);
    defer req1.deinit(alloc);
    try std.testing.expect(req1.headers_sent);
    try std.testing.expect(req1.finished);
    try std.testing.expectEqual(@as(usize, 1), agent.sessionCount());

    let req2 = try request(alloc, "https://api.example.com/posts", RequestOptions{ method: "POST" });
    defer req2.deinit(alloc);
    try req2.setHeader(alloc, "Connection", "keep-alive"); // Forbidden in H2 -> dropped
    try std.testing.expect(!req2.hasHeader("connection"));
    try req2.setHeader(alloc, "X-Trace", "123");
    try std.testing.expectEqualStrings("123", req2.getHeader("x-trace").?);
    try req2.end(alloc, &agent, "{\"title\":\"hi\"}");
    try std.testing.expectEqual(@as(usize, 1), agent.sessionCount());
    try std.testing.expectEqual(@as(u32, 3), req2.stream.?.id);

    // Deliver response + trailers
    const rh: [1]HeaderEntry = [ HeaderEntry{ name: "content-type", value: "application/json" } ];
    const tr: [1]HeaderEntry = [ HeaderEntry{ name: "grpc-status", value: "0" } ];
    const resp = try req2.deliverResponse(alloc, 201, &rh, "{\"id\":1}", &tr);
    try std.testing.expectEqual(@as(u16, 201), resp.status_code);
    try std.testing.expectEqualStrings("Created", resp.status_message);
    try std.testing.expectEqualStrings("{\"id\":1}", resp.readAll());
    try std.testing.expectEqualStrings("0", resp.trailers.get("grpc-status").?);

    // GET request must not accept body
    let req_get = try ClientRequest.init(alloc, "https://api.example.com/get", RequestOptions{ method: "GET" });
    defer req_get.deinit(alloc);
    try std.testing.expectError(Http2WrapperError.BodyNotAllowedForMethod, req_get.write(alloc, "nope"));

    // Release streams and close empty sessions
    agent.releaseStream(req1.stream.?.session_id);
    agent.releaseStream(req2.stream.?.session_id);
    try std.testing.expectEqual(@as(usize, 1), agent.emptySessionCount());
    try std.testing.expectEqual(@as(usize, 1), agent.closeEmptySessions(1));
    try std.testing.expectEqual(@as(usize, 0), agent.sessionCount());

    // TLS session cache
    try agent.tls_session_cache.set(alloc, "api.example.com:443", "ticket-xyz");
    try std.testing.expectEqualStrings("ticket-xyz", agent.tls_session_cache.get("api.example.com:443").?);
}

fn testAutoAndProxies(alloc: std.mem.Allocator): !void {
    let resolver = AutoResolver{};
    defer resolver.deinit(alloc);

    // Plain HTTP -> Http1
    let r_http = try resolver.autoRequest(alloc, "http://plain.example.com/a", AutoRequestOptions{});
    defer r_http.deinit(alloc);
    try std.testing.expectEqual(ProtocolKind.Http1, r_http.protocol_kind);

    // HTTPS with ALPN h2 + cache hit on second call
    let r_h2 = try resolver.autoRequest(alloc, "https://h2.example.com/a", AutoRequestOptions{ resolve_protocol: mockAlpnProbe });
    defer r_h2.deinit(alloc);
    try std.testing.expectEqual(ProtocolKind.Http2, r_h2.protocol_kind);
    try std.testing.expectEqual(@as(usize, 1), resolver.probe_count);

    let r_h2_cached = try resolver.autoRequest(alloc, "https://h2.example.com/b", AutoRequestOptions{ resolve_protocol: mockAlpnProbe });
    defer r_h2_cached.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), resolver.probe_count);

    // HTTPS with ALPN http/1.1 -> Https1
    let r_h1 = try resolver.autoRequest(alloc, "https://h1.example.com/a", AutoRequestOptions{ resolve_protocol: mockAlpnProbe });
    defer r_h1.deinit(alloc);
    try std.testing.expectEqual(ProtocolKind.Https1, r_h1.protocol_kind);

    // ALPN timeout
    try std.testing.expectError(
        Http2WrapperError.AlpnTimeout,
        resolver.autoRequest(alloc, "https://timeout.example.com/a", AutoRequestOptions{ resolve_protocol: mockAlpnProbe }),
    );

    // Proxies: HttpsOverHttp2, Http2OverHttp, Http2OverHttp2
    let agent = Http2Agent.init(AgentOptions{});
    defer agent.deinit(alloc);
    const p_opts = ProxyOptions{ url: "https://alice:secret@proxy.example.com:8443", raw: true };

    const p1 = try createHttpsOverHttp2(p_opts);
    let t1 = try p1.createConnection(alloc, "target.example.com", 443, &agent, mockProxyConnect);
    defer t1.deinit(alloc);
    try std.testing.expectEqual(@as(u16, 200), t1.status_code);
    try std.testing.expect(t1.encrypted);
    try std.testing.expect(std.mem.startsWith(u8, t1.proxy_authorization.?, "Basic "));

    let p2 = try Http2OverHttp.init(AgentOptions{}, ProxyOptions{ url: "http://proxy.example.com:8080" });
    defer p2.deinit(alloc);
    let t2 = try p2.createConnection(alloc, "https://target.example.com/api", mockProxyConnect);
    defer t2.deinit(alloc);
    try std.testing.expectEqualStrings("target.example.com:443", t2.target_authority);

    let p3 = try Http2OverHttp2.init(AgentOptions{}, p_opts);
    defer p3.deinit(alloc);
    try std.testing.expectError(
        Http2WrapperError.UnexpectedStatusCode,
        p3.createConnection(alloc, "https://blocked.example.com/api", mockProxyConnect),
    );
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testUtilsAndHeaders(alloc);
    try testAgentAndClientRequest(alloc);
    try testAutoAndProxies(alloc);
}
