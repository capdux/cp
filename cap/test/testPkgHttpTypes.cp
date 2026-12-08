// Regression test for packages/http-types (1:1 port of crates.io/http-types@2.12.0)

import {
    StatusCode,
    Method,
    Version,
    HttpError,
    ErrorKind,
    Headers,
    HeaderName,
    HeaderValue,
    Mime,
    MIME_JSON,
    MIME_HTML,
    mimeStrFromExtension,
    Body,
    Trailers,
    Extensions,
    HttpDateTime,
    AuthenticationScheme,
    Authorization,
    BasicAuth,
    WwwAuthenticate,
    Age,
    Expires,
    CacheControl,
    CacheDirective,
    CacheDirectiveKind,
    ClearSiteData,
    ClearSiteDataDirective,
    ETag,
    IfMatch,
    IfNoneMatch,
    IfModifiedSince,
    IfUnmodifiedSince,
    LastModified,
    Vary,
    Encoding,
    EncodingProposal,
    AcceptEncoding,
    ContentEncoding,
    Accept,
    ContentLength,
    ContentType,
    TransferCoding,
    TransferEncoding,
    Te,
    Forwarded,
    ContentSecurityPolicy,
    applyDefaultSecurityHeaders,
    TimingAllowOrigin,
    Allow,
    RetryAfter,
    TraceContext,
    ServerTiming,
    ServerTimingMetric,
    Request,
    Response,
    CONTENT_TYPE,
    CONTENT_LENGTH,
    AUTHORIZATION,
    X_CONTENT_TYPE_OPTIONS,
    SameSite,
    Cookie,
    CookieJar,
    CorsPolicy,
    RangeHeader,
    ContentRange,
    LinkHeader,
    ContentDisposition,
    parseHttp1Request,
    encodeHttp1Request,
    encodeChunkedBody,
    decodeChunkedBody,
    HttpUrl,
    QueryParams,
    TypedCsp,
    parseServerTiming,
    ForwardedList,
    AcceptLanguage,
    MultipartForm,
    parseSfDict,
    evaluatePreconditions,
    PreconditionOutcome,
    HostHeader,
    StrictTransportSecurity,
    SseEvent,
    WebSocketHandshakeRequest,
} from "../../packages/http-types/src/index.cp";

const std = @import("std");

fn expectEq(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual=\"{s}\" expected=\"{s}\"\n", .{ actual, expected });
        return error.TestFailed;
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. StatusCode, Method, Version
    if (StatusCode.fromU16(200).? != StatusCode.Ok) return error.TestFailed;
    if (StatusCode.fromStr("404").? != StatusCode.NotFound) return error.TestFailed;
    try expectEq(StatusCode.ImATeapot.canonicalReason(), "I'm a teapot");
    if (!StatusCode.Ok.isSuccess() || !StatusCode.NotFound.isClientError() || !StatusCode.BadGateway.isServerError()) {
        return error.TestFailed;
    }

    if (Method.fromStr("POST").? != Method.Post) return error.TestFailed;
    if (!Method.Get.isSafe() || !Method.Put.isIdempotent() || Method.Post.isSafe()) return error.TestFailed;
    try expectEq(Method.PropFind.asStr(), "PROPFIND");

    if (Version.fromStr("HTTP/1.1").? != Version.Http1_1) return error.TestFailed;
    try expectEq(Version.Http2_0.asStr(), "HTTP/2");
    if (Version.Http1_0.cmp(Version.Http1_1) >= 0) return error.TestFailed;

    // 2. HttpDateTime (IMF-fixdate, RFC 850, asctime)
    {
        const dt1 = HttpDateTime.parse("Sun, 06 Nov 1994 08:49:37 GMT").?;
        const dt2 = HttpDateTime.parse("Sunday, 06-Nov-94 08:49:37 GMT").?;
        const dt3 = HttpDateTime.parse("Sun Nov  6 08:49:37 1994").?;
        if (!dt1.eql(dt2) || !dt1.eql(dt3)) return error.TestFailed;
        let dbuf: [32]u8 = undefined;
        try expectEq(dt1.formatImf(&dbuf), "Sun, 06 Nov 1994 08:49:37 GMT");
    }

    // 3. Headers (case-insensitive)
    {
        let hdrs = Headers.init(alloc);
        defer hdrs.deinit();
        if (!(try hdrs.insert("Content-Type", "application/json"))) return error.TestFailed;
        if (!(try hdrs.append("X-Custom", "v1"))) return error.TestFailed;
        if (!(try hdrs.append("x-custom", "v2"))) return error.TestFailed;
        try expectEq(hdrs.getStr("content-type").?, "application/json");
        try expectEq(hdrs.getFirstStr("X-CUSTOM").?, "v1");
        try expectEq(hdrs.getStr("X-CUSTOM").?, "v2");
        if (hdrs.get("x-custom").?.len() != 2) return error.TestFailed;
    }

    // 4. Mime parsing, parameters, wildcard matching, extension lookup
    {
        let m = Mime.parse(alloc, "TEXT/HTML; charset=\"utf-8\"; boundary=abc").?;
        defer m.deinit();
        try expectEq(m.basetype(), "text");
        try expectEq(m.subtype(), "html");
        try expectEq(m.essence(), "text/html");
        try expectEq(m.charset().?, "utf-8");
        try expectEq(m.param("boundary").?, "abc");
        try expectEq(mimeStrFromExtension(".json").?, MIME_JSON);

        let wild = Mime.parse(alloc, "text/*").?;
        defer wild.deinit();
        if (!wild.matches(m)) return error.TestFailed;
    }

    // 5. Auth: BasicAuth (cap:base64 round-trip) & WwwAuthenticate
    {
        let hdrs = Headers.init(alloc);
        defer hdrs.deinit();
        let ba = try BasicAuth.init(alloc, "aladdin", "opensesame");
        defer ba.deinit();
        try ba.apply(&hdrs);
        try expectEq(hdrs.getStr(AUTHORIZATION).?, "Basic YWxhZGRpbjpvcGVuc2VzYW1l");

        let parsed = BasicAuth.fromHeaders(alloc, &hdrs).?;
        defer parsed.deinit();
        try expectEq(parsed.username(), "aladdin");
        try expectEq(parsed.password(), "opensesame");

        let www = WwwAuthenticate.parse(alloc, "Basic realm=\"Admin Area\", charset=\"UTF-8\"").?;
        defer www.deinit();
        try expectEq(www.realm(), "Admin Area");
        if (!www.isUtf8()) return error.TestFailed;
    }

    // 6. CacheControl, Age, ClearSiteData
    {
        let cc = CacheControl.parse(alloc, "public, max-age=3600, immutable").?;
        defer cc.deinit();
        if (cc.maxAge().? != 3600) return error.TestFailed;
        if (!cc.containsKind(CacheDirectiveKind.Public) || !cc.containsKind(CacheDirectiveKind.Immutable)) {
            return error.TestFailed;
        }
        const cc_str = try cc.toHeaderValue(alloc);
        defer alloc.free(cc_str);
        try expectEq(cc_str, "public, max-age=3600, immutable");

        let csd = ClearSiteData.parse(alloc, "\"cache\", \"cookies\"").?;
        defer csd.deinit();
        if (!csd.contains(ClearSiteDataDirective.Cache) || !csd.contains(ClearSiteDataDirective.Cookies)) {
            return error.TestFailed;
        }
    }

    // 7. Conditional: ETag, IfMatch, IfNoneMatch, Vary
    {
        let strong = try ETag.strong(alloc, "abc123");
        defer strong.deinit();
        let weak = try ETag.weakTag(alloc, "abc123");
        defer weak.deinit();
        if (strong.strongEq(weak)) return error.TestFailed;
        if (!strong.weakEq(weak)) return error.TestFailed;

        let inm = IfNoneMatch.parse(alloc, "W/\"abc123\", \"def\"").?;
        defer inm.deinit();
        if (!inm.matches(strong)) return error.TestFailed;

        let vary = Vary.parse(alloc, "Accept-Encoding, User-Agent").?;
        defer vary.deinit();
        if (!vary.contains("accept-encoding") || !vary.contains("user-agent")) return error.TestFailed;
    }

    // 8. Content Negotiation: AcceptEncoding & Accept
    {
        let ae = AcceptEncoding.parse(alloc, "gzip;q=0.8, br;q=1.0, deflate;q=0.5").?;
        defer ae.deinit();
        const avail: [2]Encoding = [Encoding.Gzip, Encoding.Brotli];
        if (ae.negotiate(avail[0..2]).? != Encoding.Brotli) return error.TestFailed;

        let acc = Accept.parse(alloc, "text/html;q=0.7, application/json;q=0.9").?;
        defer acc.deinit();
        const mimes: [2][]const u8 = ["text/html", "application/json"];
        try expectEq(acc.negotiate(mimes[0..2]).?, "application/json");
    }

    // 9. Forwarded, Security, Allow, RetryAfter, TraceContext, ServerTiming
    {
        let fwd = Forwarded.parse(alloc, "for=192.0.2.60;proto=https;by=203.0.113.43").?;
        defer fwd.deinit();
        try expectEq(fwd.forwardedFor().?, "192.0.2.60");
        try expectEq(fwd.proto().?, "https");

        let tc = TraceContext.parse(alloc, "00-4bf92f3577b34da6a3ce929d0e0e4736-00f067aa0ba902b7-01").?;
        defer tc.deinit();
        if (!tc.isSampled()) return error.TestFailed;

        let st = ServerTiming.init(alloc);
        defer st.deinit();
        try st.push(try ServerTimingMetric.init(alloc, "db", 12.5, "postgres"));
        const st_str = try st.toHeaderValue(alloc);
        defer alloc.free(st_str);
        try expectEq(st_str, "db;dur=12.5;desc=\"postgres\"");
    }

    // 10. Request & Response
    {
        let req = try Request.post(alloc, "https://example.com/api/items?page=2&sort=asc");
        defer req.deinit();
        try req.setBodyJsonStr("{\"ok\":true}");
        try expectEq(req.query().?, "page=2&sort=asc");
        try expectEq(req.headerStr(CONTENT_TYPE).?, "application/json");
        try expectEq(req.headerStr(CONTENT_LENGTH).?, "11");
        try expectEq(req.bodyBytes(), "{\"ok\":true}");

        let res = Response.ok(alloc);
        defer res.deinit();
        try applyDefaultSecurityHeaders(&res.headers);
        try res.setBodyString("hello world");
        try expectEq(res.headerStr(X_CONTENT_TYPE_OPTIONS).?, "nosniff");
        try expectEq(res.bodyBytes(), "hello world");
    }

    // 11. Cookies & CookieJar
    {
        let c = Cookie.parseSetCookie(alloc, "sid=xyz987; Path=/api; HttpOnly; Secure; SameSite=Strict; Max-Age=3600").?;
        defer c.deinit();
        try expectEq(c.name(), "sid");
        try expectEq(c.value(), "xyz987");
        try expectEq(c.path().?, "/api");
        if (!c.isHttpOnly() || !c.isSecure() || c.sameSite().? != SameSite.Strict || c.maxAge().? != 3600) {
            return error.TestFailed;
        }
        let jar = CookieJar.init(alloc);
        defer jar.deinit();
        try jar.parseCookieHeader("a=1; b=two");
        try expectEq(jar.getValue("a").?, "1");
        try expectEq(jar.getValue("b").?, "two");
    }

    // 12. CORS, Range, Link, Content-Disposition
    {
        let cors = try CorsPolicy.permissive(alloc);
        defer cors.deinit();
        if (!cors.isPreflightAllowed("https://app.example", Method.Post, "Content-Type, Authorization")) {
            return error.TestFailed;
        }

        let rh = RangeHeader.parse(alloc, "bytes=0-99, -50").?;
        defer rh.deinit();
        const r0 = rh.specs.items[0].resolve(1000).?;
        if (r0.start != 0 || r0.end != 99 || r0.length() != 100) return error.TestFailed;
        const r1 = rh.specs.items[1].resolve(1000).?;
        if (r1.start != 950 || r1.end != 999) return error.TestFailed;
        const cr = ContentRange.parse("bytes 0-99/1000").?;
        if (cr.complete_length.? != 1000 || cr.range.?.end != 99) return error.TestFailed;

        let lh = LinkHeader.parse(alloc, "<https://ex.com/p2>; rel=\"next\", <https://ex.com/p1>; rel=\"prev\"").?;
        defer lh.deinit();
        try expectEq(lh.findByRel("next").?.uri(), "https://ex.com/p2");

        let cd = ContentDisposition.parse(alloc, "attachment; filename=\"report.pdf\"").?;
        defer cd.deinit();
        try expectEq(cd.filename().?, "report.pdf");
    }

    // 13. HTTP/1.1 codec + Chunked transfer + HttpUrl + QueryParams
    {
        const raw_req = "POST /submit HTTP/1.1\r\nHost: example.com\r\nContent-Length: 5\r\n\r\nhello";
        let req = (try parseHttp1Request(alloc, raw_req)).?;
        defer req.deinit();
        if (req.method() != Method.Post) return error.TestFailed;
        try expectEq(req.bodyBytes(), "hello");

        const chunked = try encodeChunkedBody(alloc, "hello world!", 5, null);
        defer alloc.free(chunked);
        let decoded = (try decodeChunkedBody(alloc, chunked)).?;
        defer decoded.deinit();
        try expectEq(decoded.data, "hello world!");

        let u = HttpUrl.parse(alloc, "https://Example.COM:8443/a/b?k=v+1#sec").?;
        defer u.deinit();
        try expectEq(u.host(), "example.com");
        if (u.port().? != 8443) return error.TestFailed;
        let qp = try QueryParams.parse(alloc, u.query().?);
        defer qp.deinit();
        try expectEq(qp.get("k").?, "v 1");
    }

    // 14. TypedCsp, ServerTiming parser, ForwardedList, AcceptLanguage, Multipart, RFC 8941, CachePolicy, HSTS, SSE
    {
        let csp = TypedCsp.parse(alloc, "default-src 'self'; script-src 'nonce-abc123' https:").?;
        defer csp.deinit();
        if (csp.rules.items.len != 2) return error.TestFailed;

        let st = parseServerTiming(alloc, "db;dur=42.5;desc=\"pg\", cache;desc=\"hit\"").?;
        defer st.deinit();
        if (st.metrics.items.len != 2) return error.TestFailed;

        let al = AcceptLanguage.parse(alloc, "fr-FR;q=0.5, en-US;q=0.9").?;
        defer al.deinit();
        const langs: [2][]const u8 = ["fr", "en"];
        try expectEq(al.negotiate(langs[0..2]).?, "en");

        let form = try MultipartForm.init(alloc, "BOUND123");
        defer form.deinit();
        try form.addText("user", "alice");
        try form.addFile("avatar", "a.png", "image/png", "PNGDATA");
        const wire = try form.encode(alloc);
        defer alloc.free(wire);
        let parsed_form = (try MultipartForm.parse(alloc, "BOUND123", wire)).?;
        defer parsed_form.deinit();
        try expectEq(parsed_form.findField("user").?.data(), "alice");
        try expectEq(parsed_form.findField("avatar").?.data(), "PNGDATA");

        let dict = parseSfDict(alloc, "u=3, i, name=\"cp\"").?;
        defer dict.deinit();
        if (dict.get("u").?.bare.int_val != 3) return error.TestFailed;
        if (!dict.get("i").?.bare.bool_val) return error.TestFailed;

        let hdrs = Headers.init(alloc);
        defer hdrs.deinit();
        * = try hdrs.insert("If-None-Match", "\"v1\"");
        let et = try ETag.strong(alloc, "v1");
        defer et.deinit();
        if (evaluatePreconditions(alloc, Method.Get, &hdrs, &et, null) != PreconditionOutcome.NotModified) {
            return error.TestFailed;
        }

        let host = HostHeader.parse(alloc, "[::1]:8080").?;
        defer host.deinit();
        if (host.port().? != 8080) return error.TestFailed;

        const hsts = StrictTransportSecurity.parse("max-age=31536000; includeSubDomains; preload").?;
        if (hsts.max_age_secs != 31536000 || !hsts.include_sub_domains || !hsts.preload) {
            return error.TestFailed;
        }

        let ev = try SseEvent.init(alloc, "line1\nline2");
        defer ev.deinit();
        try ev.setId("42");
        try ev.setEvent("update");
        const sse_wire = try ev.encode(alloc);
        defer alloc.free(sse_wire);
        let ev2 = (try SseEvent.parse(alloc, sse_wire)).?;
        defer ev2.deinit();
        try expectEq(ev2.id().?, "42");
        try expectEq(ev2.event().?, "update");
        try expectEq(ev2.data(), "line1\nline2");
    }

    std.debug.print("testPkgHttpTypes: ALL PASS\n", .{});
}
