// cap/test/testPkgSoup3.cp — Comprehensive test suite for packages/soup3 (crates.io/soup3@0.9.0)

const std = @import("std");
import {
    SOUP_MAJOR_VERSION,
    checkVersion,
    Status,
    statusFromCode,
    statusGetPhrase,
    HTTPVersion,
    DateFormat,
    SameSitePolicy,
    MessageHeadersType,
    WebsocketCloseCode,
    WebsocketConnectionType,
    WebsocketState,
    Uri,
    FormData,
    formDecode,
    HttpDateTime,
    tldGetBaseDomain,
    MessageHeaders,
    ByteRange,
    Multipart,
    ContentSniffer,
    Cookie,
    CookieJar,
    Auth,
    AuthDomain,
    HSTSPolicy,
    HSTSEnforcer,
    Cache,
    CacheType,
    SoupMessage,
    Server,
    Session,
    SessionBuilder,
    ServerBuilder,
    MessageBuilder,
    computeWebsocketAccept,
    WebsocketConnection,
    encodeChunked,
    decodeChunked,
    CacheControl,
    EntityTag,
    PreconditionOutcome,
    evaluatePreconditions,
    ConnectionKey,
    ConnectionPool,
    ProxyResolver,
    RedirectPolicy,
    MediaType,
    negotiateMediaType,
    parseLinkHeader,
    LinkEntry,
    ForwardedEntry,
    parseHttpDate,
    Http2FrameType,
    Http2FrameHeader,
    Http2Settings,
    hpackStaticLookup,
    hpackEncodeInt,
    hpackDecodeInt,
    pslIsPublicSuffix,
    pslGetBaseDomain,
    pslIsSameSite,
    mimeTypeForPath,
    isHopByHopHeader,
    lookupStandardHeader,
    SseEvent,
    parseSseStream,
    computeContentDigestSha256,
    verifyContentDigestSha256,
    RetryPolicy,
    RateLimiter,
    CircuitBreaker,
    CircuitState,
    TraceParent,
    RobotsTxt,
    PathRouter,
    SecurityHeaders,
    signCookieValue,
    verifySignedCookieValue,
} from "../../packages/soup3/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // 1. Version, Status & URI
    assertTrue(SOUP_MAJOR_VERSION == 3 && checkVersion(3, 6, 0), "soup3 version 3.6.0");
    assertTrue(statusFromCode(200) == Status.Ok, "Status.Ok");
    assertTrue(std.mem.eql(u8, statusGetPhrase(404), "Not Found"), "404 phrase");

    const uri = try Uri.parse("https://user:pass@api.example.co.uk:8443/v1/items?page=2#top");
    assertTrue(std.mem.eql(u8, uri.scheme, "https"), "uri scheme");
    assertTrue(std.mem.eql(u8, uri.host, "api.example.co.uk"), "uri host");
    assertTrue(uri.port == 8443, "uri port");
    assertTrue(std.mem.eql(u8, uri.path, "/v1/items"), "uri path");
    assertTrue(std.mem.eql(u8, uri.query, "page=2"), "uri query");

    // 2. Form codec & TLD/PSL
    let form = FormData.init();
    try form.add("q", "hello world");
    try form.add("lang", "cp+zig");
    const enc_form = try form.encode(alloc);
    const dec_form = try formDecode(alloc, enc_form);
    const qv = dec_form.get("q");
    assertTrue(qv != null && std.mem.eql(u8, qv.?, "hello world"), "form roundtrip");

    const base_dom = try tldGetBaseDomain("api.example.co.uk");
    assertTrue(std.mem.eql(u8, base_dom, "example.co.uk"), "tldGetBaseDomain co.uk");
    assertTrue(pslIsPublicSuffix("co.uk") && pslIsPublicSuffix("github.io"), "pslIsPublicSuffix");
    const psl_base = try pslGetBaseDomain("app.sub.example.co.jp");
    assertTrue(std.mem.eql(u8, psl_base, "example.co.jp"), "pslGetBaseDomain co.jp");
    assertTrue(pslIsSameSite("a.example.co.uk", "b.example.co.uk"), "pslIsSameSite");

    // 3. Headers, Multipart & ContentSniffer
    let hdrs = MessageHeaders.init(MessageHeadersType.Request);
    try hdrs.append("Accept", "text/html");
    try hdrs.append("Accept", "application/json");
    try hdrs.setHeader("Range", "bytes=0-499");
    let ranges: [4]ByteRange = undefined;
    let ri: usize = 0;
    while (ri < 4) { ranges[ri] = ByteRange.init(0, 0); ri = ri + 1; }
    const rcnt = hdrs.getRanges(1000, ranges[0..]);
    assertTrue(rcnt == 1 && ranges[0].length() == 500, "Range parsing");

    let mp = Multipart.init("multipart/form-data", "BOUNDARY123");
    let disp_buf: [128]u8 = std.mem.zeroes([128]u8);
    try mp.appendFormString("field1", "value1", disp_buf[0..]);
    const mp_wire = try mp.serialize(alloc);
    const mp_parsed = try Multipart.parse("BOUNDARY123", mp_wire);
    assertTrue(mp_parsed.getLength() == 1, "Multipart roundtrip count");
    const part0 = mp_parsed.getPart(0);
    assertTrue(part0 != null && std.mem.eql(u8, part0.?.body, "value1"), "Multipart part body");

    const sniffer = ContentSniffer.init();
    assertTrue(std.mem.eql(u8, sniffer.sniff("application/octet-stream", "<!DOCTYPE html><html>"), "text/html"), "ContentSniffer HTML");
    assertTrue(std.mem.eql(u8, mimeTypeForPath("/assets/app.wasm"), "application/wasm"), "mimeTypeForPath wasm");
    assertTrue(isHopByHopHeader("Transfer-Encoding"), "isHopByHopHeader");
    assertTrue(lookupStandardHeader("content-type") != null, "lookupStandardHeader");

    // 4. Cookies, Auth, HSTS, Cache, Server & Session end-to-end
    let sess_b = SessionBuilder.init();
    let sess = sess_b.userAgent("Soup3Test/1.0").timeout(30).build();
    let srv_b = ServerBuilder.init();
    let srv = srv_b.serverHeader("Soup3Server/1.0").build();
    try srv.addStaticHandler("/api/hello", 200, "application/json", "{\"ok\":true}");
    let auth_dom = AuthDomain.basic("Admin", "alice", "secret");
    try auth_dom.addPath("/admin");
    try srv.addAuthDomain(auth_dom);
    try srv.addStaticHandler("/admin/panel", 200, "text/plain", "secret-panel");

    let msg_b = MessageBuilder.init("GET", "http://example.com/api/hello");
    let msg = try msg_b.build(alloc);
    defer msg.deinit();
    try sess.sendLocal(alloc, &srv, &msg, 1700000000);
    assertTrue(msg.getStatusCode() == 200, "Session->Server 200 OK");
    assertTrue(std.mem.eql(u8, msg.response_body.flatten(), "{\"ok\":true}"), "Session->Server body");

    // Auth-protected endpoint: first 401, then 200 with cached Auth
    let msg_adm = try SoupMessage.init(alloc, "GET", "http://example.com/admin/panel");
    defer msg_adm.deinit();
    try sess.sendLocal(alloc, &srv, &msg_adm, 1700000000);
    assertTrue(msg_adm.getStatusCode() == 401, "Admin without auth -> 401");

    let basic_auth = Auth.basic("example.com", "Admin");
    basic_auth.authenticate("alice", "secret");
    try sess.auth_manager.useAuth(try Uri.parse("http://example.com/admin"), basic_auth);
    let msg_adm2 = try SoupMessage.init(alloc, "GET", "http://example.com/admin/panel");
    defer msg_adm2.deinit();
    try sess.sendLocal(alloc, &srv, &msg_adm2, 1700000000);
    assertTrue(msg_adm2.getStatusCode() == 200, "Admin with auth -> 200");

    // HSTS upgrade
    const hsts_pol = try HSTSPolicy.parseHeader("secure.example.com", "max-age=31536000; includeSubDomains", 1700000000);
    try sess.hsts_enforcer.setPolicy(hsts_pol);
    const upgraded = sess.hsts_enforcer.upgradeUri(try Uri.parse("http://sub.secure.example.com/x"), 1700000100);
    assertTrue(std.mem.eql(u8, upgraded.scheme, "https"), "HSTS upgraded http -> https");

    // Cookie Jar
    try sess.cookie_jar.setCookie(uri, "sid=abc123; Path=/v1; Secure; HttpOnly; SameSite=Strict");
    let cbuf: [256]u8 = std.mem.zeroes([256]u8);
    const chdr = sess.cookie_jar.getCookies(uri, true, cbuf[0..]);
    assertTrue(std.mem.eql(u8, chdr, "sid=abc123"), "CookieJar getCookies");

    // 5. WebSocket RFC 6455 handshake & masked frame roundtrip
    let acc_buf: [64]u8 = std.mem.zeroes([64]u8);
    const accept = computeWebsocketAccept("dGhlIHNhbXBsZSBub25jZQ==", acc_buf[0..]);
    assertTrue(std.mem.eql(u8, accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), "RFC 6455 Sec-WebSocket-Accept vector");

    let ws_client = WebsocketConnection.init(uri, WebsocketConnectionType.Client, "https://example.com", "chat");
    let ws_server = WebsocketConnection.init(uri, WebsocketConnectionType.Server, "", "chat");
    const wire_frame = try ws_client.encodeText(alloc, "hello websocket");
    let decoded_frame = try ws_server.receiveFrame(alloc, wire_frame);
    defer decoded_frame.deinit();
    assertTrue(std.mem.eql(u8, decoded_frame.payload, "hello websocket"), "WS masked frame roundtrip");

    // 6. Chunked Transfer-Encoding, Cache-Control, ETag, ConnectionPool, HTTP/2, SSE, Router, Signed Cookies
    const chunked = try encodeChunked(alloc, "Hello Chunked World!", 5);
    let unchunked = try decodeChunked(alloc, chunked);
    defer unchunked.deinit();
    assertTrue(std.mem.eql(u8, unchunked.body, "Hello Chunked World!"), "Chunked codec roundtrip");

    const cc = CacheControl.parse("public, max-age=3600, must-revalidate");
    assertTrue(cc.is_public && cc.must_revalidate && cc.max_age != null && cc.max_age.? == 3600, "CacheControl parse");

    let cond_hdrs = MessageHeaders.init(MessageHeadersType.Request);
    try cond_hdrs.setHeader("If-None-Match", "\"v1\"");
    const outcome = evaluatePreconditions("GET", cond_hdrs, EntityTag.strong("v1"), null, null, null);
    assertTrue(outcome == PreconditionOutcome.NotModified304, "If-None-Match -> 304");

    let pool = ConnectionPool.init(10, 2, 60);
    const ckey = ConnectionKey.fromUri(uri);
    const cid1 = try pool.acquire(ckey, 1000);
    assertTrue(pool.release(cid1, true, 1001), "pool release");
    const cid2 = try pool.acquire(ckey, 1002);
    assertTrue(cid1 == cid2, "pool keep-alive reuse");

    // HTTP/2 frame & HPACK int
    let h2_buf: [9]u8 = std.mem.zeroes([9]u8);
    const h2_hdr = Http2FrameHeader.init(36, Http2FrameType.Settings, 0, 0);
    try h2_hdr.encode(h2_buf[0..]);
    const h2_dec = try Http2FrameHeader.decode(h2_buf[0..]);
    assertTrue(h2_dec.length == 36 && h2_dec.frame_type == Http2FrameType.Settings, "HTTP/2 frame header roundtrip");
    assertTrue(hpackStaticLookup(2) != null, "HPACK static table");
    let hp_buf: [16]u8 = std.mem.zeroes([16]u8);
    const hp_len = try hpackEncodeInt(1337, 5, 0, hp_buf[0..]);
    const hp_res = try hpackDecodeInt(hp_buf[0..hp_len], 5);
    assertTrue(hp_res.value == 1337, "HPACK integer codec");

    // SSE & Content-Digest & Router & Signed Cookies
    let sse_events: [4]SseEvent = undefined;
    let si: usize = 0;
    while (si < 4) { sse_events[si] = SseEvent.init("message", ""); si = si + 1; }
    const scnt = parseSseStream("id: 1\nevent: update\ndata: hello\n\n", sse_events[0..]);
    assertTrue(scnt == 1 && std.mem.eql(u8, sse_events[0].event_type, "update") && std.mem.eql(u8, sse_events[0].data, "hello"), "SSE parse");

    let dig_buf: [128]u8 = std.mem.zeroes([128]u8);
    const dig = computeContentDigestSha256("payload", dig_buf[0..]);
    assertTrue(verifyContentDigestSha256("payload", dig), "Content-Digest SHA-256");

    let router = PathRouter.init();
    try router.add("GET", "/users/:id/posts/:pid", 42);
    const rmatch = router.match("GET", "/users/alice/posts/99");
    assertTrue(rmatch.matched && rmatch.route_id == 42, "PathRouter matched");
    assertTrue(std.mem.eql(u8, rmatch.getParam("id").?, "alice"), "PathRouter :id");

    let sig_buf: [128]u8 = std.mem.zeroes([128]u8);
    const signed = try signCookieValue("session=42", "topsecret", sig_buf[0..]);
    const verified = verifySignedCookieValue(signed, "topsecret");
    assertTrue(verified != null && std.mem.eql(u8, verified.?, "session=42"), "HMAC signed cookie");

    // Middleware: Retry, RateLimiter, CircuitBreaker, TraceParent, RobotsTxt
    const rp = RetryPolicy.defaultPolicy();
    assertTrue(rp.shouldRetry(0, 503) && rp.backoffDelayMs(2) == 800, "RetryPolicy");
    let rl = RateLimiter.init(2.0, 1.0, 0);
    assertTrue(rl.tryAcquire(1.0, 0) && rl.tryAcquire(1.0, 0) && !rl.tryAcquire(1.0, 0), "RateLimiter");
    let cb = CircuitBreaker.init(2, 5000);
    cb.recordFailure(1000);
    cb.recordFailure(1001);
    assertTrue(cb.getState() == CircuitState.Open && !cb.allowRequest(2000), "CircuitBreaker Open");
    assertTrue(cb.allowRequest(7000) && cb.getState() == CircuitState.HalfOpen, "CircuitBreaker HalfOpen");
    const tp = try TraceParent.parse("00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01");
    assertTrue(tp.isSampled(), "TraceParent sampled");
    const robots = RobotsTxt.parse("User-agent: *\nDisallow: /private\nAllow: /private/public\n", "Soup3Bot");
    assertTrue(!robots.isAllowed("/private/secret") && robots.isAllowed("/private/public/x"), "RobotsTxt");

    const dt = try parseHttpDate("Sun, 06 Nov 1994 08:49:37 GMT");
    assertTrue(dt.year == 1994 && dt.month == 11 && dt.day == 6, "parseHttpDate");

    std.debug.print("testPkgSoup3: ALL PASSED\n", .{});
}
