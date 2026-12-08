import {
    H3,
    H3Config,
    H3Event,
    createApp,
    createError,
    getMethod,
    getRouterParam,
    getQueryParam,
    getResponseStatus,
    getResponseHeader,
    setResponseHeader,
    setServerTiming,
    sendJson,
    sendText,
    sendRedirect,
    sendNoContent,
    CookieSerializeOptions,
    SameSite,
    setCookie,
    getCookie,
    setChunkedCookie,
    getChunkedCookie,
    parseUrlEncodedForm,
    freeFormFields,
    parseMultipartFormData,
    freeMultipartParts,
    requireBasicAuth,
    getRequestFingerprint,
    H3CorsOptions,
    CorsOriginMode,
    handleCors,
    parseCacheControl,
    formatCacheControl,
    computeEtag,
    MemoryCacheStore,
    CachedEventHandler,
    CachedHandlerOptions,
    CacheLookupStatus,
    ProxyOptions,
    buildProxyRequest,
    Session,
    SessionConfig,
    sealSession,
    unsealSession,
    RouteRule,
    RouteRuleHeader,
    RouteRuleEngine,
    isWebSocketUpgrade,
    computeWebSocketAccept,
    applyWebSocketUpgradeHeaders,
    JsonRpcDispatcher,
    parseTraceparent,
    RateLimiter,
    negotiateMediaType,
    StaticAssetRouter,
    EventStreamHub,
    EventStreamMessage,
    CookieJar,
    RuntimeAdapter,
    ServeAdapterOptions,
} from "../../packages/h3/src/index.cp";
const std = @import("std");

fn handleUser(event: *H3Event, allocator: std.mem.Allocator): !void {
    const id = getRouterParam(event, "id") orelse "0";
    const fmt = getQueryParam(event, "fmt") orelse "json";
    const body = try std.fmt.allocPrint(allocator, "{{\"id\":\"{s}\",\"fmt\":\"{s}\"}}", .{ id, fmt });
    defer allocator.free(body);
    try setServerTiming(event, allocator, "db", 1.25, "lookup");
    try sendJson(event, allocator, body, 200);
}

fn handleWildcard(event: *H3Event, allocator: std.mem.Allocator): !void {
    const rest = getRouterParam(event, "path") orelse "";
    try sendText(event, allocator, rest, 200);
}

fn handleCached(event: *H3Event, allocator: std.mem.Allocator): !void {
    try sendText(event, allocator, "cached-payload", 200);
}

fn rpcAdd(allocator: std.mem.Allocator, params_json: []const u8): ![]u8 {
    * = params_json;
    return try allocator.dupe(u8, "42");
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. H3 App + RadixRouter (:param, **:path, 404, RouteRules)
    let app = createApp(H3Config{ debug: true });
    defer app.deinit(allocator);
    try app.get(allocator, "/api/users/:id", handleUser);
    try app.get(allocator, "/files/**:path", handleWildcard);

    let ev1 = try app.request(allocator, "GET", "http://localhost/api/users/42?fmt=short", "");
    defer ev1.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 200), getResponseStatus(&ev1));
    try std.testing.expectEqualStrings("{\"id\":\"42\",\"fmt\":\"short\"}", ev1.res.body);
    try std.testing.expect(getResponseHeader(&ev1, "server-timing") != null);

    let ev_wild = try app.request(allocator, "GET", "http://localhost/files/a/b/c.txt", "");
    defer ev_wild.deinit(allocator);
    try std.testing.expectEqualStrings("a/b/c.txt", ev_wild.res.body);

    let ev404 = try app.request(allocator, "GET", "http://localhost/missing", "");
    defer ev404.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 404), getResponseStatus(&ev404));

    // 2. Cookies, chunked cookies, and CookieJar
    let ev_c = try H3Event.init(allocator, "GET", "http://localhost/", "");
    defer ev_c.deinit(allocator);
    try setCookie(&ev_c, allocator, "sid", "hello world", CookieSerializeOptions{ http_only: true, same_site: SameSite.Lax });
    let jar = CookieJar.init();
    defer jar.deinit(allocator);
    try jar.captureFromEvent(allocator, &ev_c);
    try std.testing.expectEqualStrings("hello world", jar.get("sid").?);

    // 3. Body parsers: URL-encoded form, Multipart, BasicAuth, Fingerprint
    const fields = try parseUrlEncodedForm(allocator, "name=CP%20Lang&ver=2");
    defer freeFormFields(allocator, fields);
    try std.testing.expectEqual(@as(usize, 2), fields.len);
    try std.testing.expectEqualStrings("CP Lang", fields[0].value);

    const mp_body = "--B\r\nContent-Disposition: form-data; name=\"file\"; filename=\"a.txt\"\r\nContent-Type: text/plain\r\n\r\nhello\r\n--B--\r\n";
    const parts = try parseMultipartFormData(allocator, mp_body, "B");
    defer freeMultipartParts(allocator, parts);
    try std.testing.expectEqual(@as(usize, 1), parts.len);
    try std.testing.expectEqualStrings("a.txt", parts[0].filename);
    try std.testing.expectEqualStrings("hello", parts[0].data);

    let ev_auth = try H3Event.init(allocator, "GET", "http://localhost/admin", "");
    defer ev_auth.deinit(allocator);
    // "admin:secret" in base64 = "YWRtaW46c2VjcmV0"
    try ev_auth.req.headers.set(allocator, "authorization", "Basic YWRtaW46c2VjcmV0");
    try std.testing.expect(try requireBasicAuth(&ev_auth, allocator, "admin", "secret", "Admin"));
    const fp = try getRequestFingerprint(allocator, &ev_auth, true, true, true, false);
    defer allocator.free(fp);
    try std.testing.expectEqual(@as(usize, 64), fp.len);

    // 4. CORS preflight handling
    let ev_cors = try H3Event.init(allocator, "OPTIONS", "http://localhost/api/users/1", "");
    defer ev_cors.deinit(allocator);
    try ev_cors.req.headers.set(allocator, "origin", "https://example.com");
    try ev_cors.req.headers.set(allocator, "access-control-request-method", "POST");
    const preflight_handled = try handleCors(&ev_cors, allocator, H3CorsOptions{
        origin_mode: CorsOriginMode.Wildcard,
        credentials: true,
    });
    try std.testing.expect(preflight_handled);
    try std.testing.expectEqual(@as(u16, 204), ev_cors.res.status);
    try std.testing.expectEqualStrings("https://example.com", getResponseHeader(&ev_cors, "access-control-allow-origin").?);

    // 5. Cache-Control, ETag, and SWR CachedEventHandler
    const cc = parseCacheControl("public, max-age=60, stale-while-revalidate=300");
    try std.testing.expect(cc.public_cache);
    try std.testing.expectEqual(@as(i64, 60), cc.max_age.?);
    try std.testing.expectEqual(@as(i64, 300), cc.stale_while_revalidate.?);

    let store = MemoryCacheStore.init(64);
    defer store.deinit(allocator);
    const cached_h = CachedEventHandler.init(&store, handleCached, CachedHandlerOptions{ max_age: 60, stale_max_age: 120, swr: true });

    let ev_m = try H3Event.init(allocator, "GET", "http://localhost/data", "");
    defer ev_m.deinit(allocator);
    let r1 = try cached_h.execute(allocator, &ev_m, 1000);
    defer r1.deinit(allocator);
    try std.testing.expectEqual(CacheLookupStatus.Miss, r1.status);

    let ev_h = try H3Event.init(allocator, "GET", "http://localhost/data", "");
    defer ev_h.deinit(allocator);
    let r2 = try cached_h.execute(allocator, &ev_h, 1010);
    defer r2.deinit(allocator);
    try std.testing.expectEqual(CacheLookupStatus.HitFresh, r2.status);
    try std.testing.expectEqualStrings("cached-payload", ev_h.res.body);

    let ev_s = try H3Event.init(allocator, "GET", "http://localhost/data", "");
    defer ev_s.deinit(allocator);
    let r3 = try cached_h.execute(allocator, &ev_s, 1080);
    defer r3.deinit(allocator);
    try std.testing.expectEqual(CacheLookupStatus.HitStale, r3.status);

    // 6. Session seal / unseal (HMAC-SHA256 authenticated)
    let sess = try Session.init(allocator, "s-42", 1700000000);
    defer sess.deinit(allocator);
    try sess.set(allocator, "role", "admin");
    const token = try sealSession(allocator, &sess, "super-secret-key-32bytes");
    defer allocator.free(token);
    let unsealed = try unsealSession(allocator, token, "super-secret-key-32bytes");
    defer unsealed.deinit(allocator);
    try std.testing.expectEqualStrings("s-42", unsealed.id);
    try std.testing.expectEqualStrings("admin", unsealed.get("role").?);

    // 7. Proxy request rewriting
    let ev_p = try H3Event.init(allocator, "GET", "http://edge.local/api/items", "");
    defer ev_p.deinit(allocator);
    let preq = try buildProxyRequest(allocator, &ev_p, ProxyOptions{
        target: "https://backend.internal",
        strip_prefix: "/api",
    });
    defer preq.deinit(allocator);
    try std.testing.expectEqualStrings("https://backend.internal/items", preq.url);

    // 8. WebSocket RFC 6455 Sec-WebSocket-Accept + JSON-RPC 2.0 + StaticAssetRouter + SSE Hub + RateLimiter + Traceparent
    const ws_accept = try computeWebSocketAccept(allocator, "dGhlIHNhbXBsZSBub25jZQ==");
    defer allocator.free(ws_accept);
    try std.testing.expectEqualStrings("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", ws_accept);

    let rpc = JsonRpcDispatcher.init();
    defer rpc.deinit(allocator);
    try rpc.register(allocator, "add", rpcAdd);
    const rpc_out = try rpc.dispatch(allocator, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"add\",\"params\":[20,22]}");
    defer allocator.free(rpc_out);
    try std.testing.expectEqualStrings("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":42}", rpc_out);

    let static_r = StaticAssetRouter.init();
    defer static_r.deinit(allocator);
    try static_r.register(allocator, "/hello.txt", "0123456789", null);
    let ev_range = try H3Event.init(allocator, "GET", "http://localhost/hello.txt", "");
    defer ev_range.deinit(allocator);
    try ev_range.req.headers.set(allocator, "range", "bytes=2-5");
    try std.testing.expect(try static_r.serve(allocator, &ev_range));
    try std.testing.expectEqual(@as(u16, 206), ev_range.res.status);
    try std.testing.expectEqualStrings("2345", ev_range.res.body);

    let hub = EventStreamHub.init();
    defer hub.deinit(allocator);
    * = try hub.subscribe(allocator, "c1", "news");
    const delivered = try hub.broadcast(allocator, "news", EventStreamMessage{ event_name: "update", data: "hi" });
    try std.testing.expectEqual(@as(usize, 1), delivered);

    let rl = RateLimiter.init(2, 60);
    defer rl.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 1), (try rl.check(allocator, "1.2.3.4", 100)).?);
    try std.testing.expectEqual(@as(usize, 0), (try rl.check(allocator, "1.2.3.4", 101)).?);
    try std.testing.expect((try rl.check(allocator, "1.2.3.4", 102)) == null);

    let tc = (try parseTraceparent(allocator, "00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01")).?;
    defer tc.deinit(allocator);
    try std.testing.expect(tc.isSampled());

    const offered: [2][]const u8 = ["text/html", "application/json"];
    const chosen = (try negotiateMediaType(allocator, "text/html;q=0.5, application/json;q=0.9", &offered)).?;
    try std.testing.expectEqualStrings("application/json", chosen);

    const adapter = RuntimeAdapter.forBun(&app, ServeAdapterOptions{ port: 8080 });
    try std.testing.expectEqualStrings("bun", adapter.name());
}
