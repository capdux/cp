// cap/test/testPkgAttohttpc.cp — Comprehensive tests for attohttpc package
import {
    InvalidResponseKind,
    ErrorKind,
    AttoError,
    Charset,
    extractCharsetFromContentType,
    decodeToUtf8Alloc,
    Method,
    StatusCode,
    HeaderMap,
    HEADER_AUTHORIZATION,
    HEADER_CONTENT_TYPE,
    ParsedUrl,
    FormPair,
    encodeFormPairsAlloc,
    matchesNoProxyRule,
    ProxySettingsBuilder,
    buildConnectRequestAlloc,
    parseConnectResponse,
    MultipartFile,
    MultipartBuilder,
    ChunkedDecoder,
    encodeChunkedAlloc,
    Response,
    Session,
    get,
    post,
    IpFamily,
    SocketCandidate,
    happyEyeballsInterleaveAlloc,
    executePrepared,
    ReadBuffer,
    BodyReader,
    ContentEncoding,
    parseContentEncoding,
    encodeGzipStoredAlloc,
    decodeGzipStoredAlloc,
    CompressedReader,
    LazyMultipartReader,
    CookieJar,
    CacheControl,
} from "attohttpc";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

struct MockTransport {
    call_count: usize,
    saw_auth_on_second: bool,
    saw_connect: bool,
}

fn mockExchange(
    ctx: *anyopaque,
    allocator: std.mem.Allocator,
    host: []const u8,
    port: u16,
    use_tls: bool,
    wire_request: []const u8,
): ![]u8 {
    * = port;
    * = use_tls;
    const m: *MockTransport = unsafe { @ptrCast(@alignCast(ctx)) };
    m.call_count += 1;

    if (std.mem.startsWith(u8, wire_request, "CONNECT ")) {
        m.saw_connect = true;
        return allocator.dupe(u8, "HTTP/1.1 200 Connection Established\r\n\r\n");
    }

    if (std.mem.eql(u8, host, "origin.example")) {
        // 302 redirect to a different origin to test Authorization stripping + POST->GET rewrite
        return allocator.dupe(
            u8,
            "HTTP/1.1 302 Found\r\nLocation: http://other.example/final?ok=1\r\nContent-Length: 0\r\n\r\n",
        );
    }

    if (std.mem.indexOf(u8, wire_request, "authorization:") != null) {
        m.saw_auth_on_second = true;
    }

    // Chunked response with ISO-8859-1 charset
    return allocator.dupe(
        u8,
        "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=iso-8859-1\r\nTransfer-Encoding: chunked\r\nSet-Cookie: sid=xyz789; HttpOnly; Secure\r\n\r\n5\r\nHello\r\n5\r\n Caf\xE9\r\n0\r\n\r\n",
    );
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. URL parsing, query params, relative resolution, form encoding
    {
        let u = try ParsedUrl.parse(alloc, "https://alice:secret@api.example.com:8443/v1/items?a=1#top");
        defer u.deinit();
        assertTrue(u.isHttps());
        assertTrue((try u.effectivePort()) == 8443);
        assertTrue(std.mem.eql(u8, u.host, "api.example.com"));
        assertTrue(std.mem.eql(u8, u.username, "alice"));
        try u.appendQueryParam("q", "hello world");
        const target = try u.requestTargetAlloc(alloc);
        defer alloc.free(target);
        assertTrue(std.mem.eql(u8, target, "/v1/items?a=1&q=hello+world"));

        let rel = try u.resolveRelative(alloc, "/v2/next");
        defer rel.deinit();
        assertTrue(std.mem.eql(u8, rel.path, "/v2/next") and rel.query.len == 0);

        const pairs: [2]FormPair = [
            FormPair { key: "k1", value: "a b" },
            FormPair { key: "k2", value: "x&y" },
        ];
        const form_body = try encodeFormPairsAlloc(alloc, pairs[0..]);
        defer alloc.free(form_body);
        assertTrue(std.mem.eql(u8, form_body, "k1=a+b&k2=x%26y"));
    }

    // 2. Proxy NO_PROXY matching (wildcard, domain suffix, port, IPv4 CIDR) & CONNECT
    {
        assertTrue(matchesNoProxyRule("*.corp.local", "sub.corp.local", 443) == false);
        assertTrue(matchesNoProxyRule(".corp.local", "sub.corp.local", 443));
        assertTrue(matchesNoProxyRule("10.0.0.0/8", "10.42.1.9", 80));
        assertTrue(!matchesNoProxyRule("10.0.0.0/8", "192.168.1.1", 80));
        assertTrue(matchesNoProxyRule("localhost:8080", "localhost", 8080));
        assertTrue(!matchesNoProxyRule("localhost:8080", "localhost", 9090));

        let pb = ProxySettingsBuilder.init(alloc);
        defer pb.deinit();
        try pb.httpProxy("http://proxy.local:3128");
        try pb.httpsProxy("http://proxy.local:3128");
        try pb.noProxyList("localhost,127.0.0.1,.internal.lan");
        let ps = pb.build();
        defer ps.deinit();

        let u_ext = try ParsedUrl.parse(alloc, "https://example.org/");
        defer u_ext.deinit();
        assertTrue(ps.proxyForUrl(&u_ext) != null);
        let u_int = try ParsedUrl.parse(alloc, "http://db.internal.lan/");
        defer u_int.deinit();
        assertTrue(ps.proxyForUrl(&u_int) == null);

        const creq = try buildConnectRequestAlloc(alloc, "example.org", 443, "u", "p");
        defer alloc.free(creq);
        assertTrue(std.mem.indexOf(u8, creq, "CONNECT example.org:443 HTTP/1.1\r\n") != null);
        assertTrue(std.mem.indexOf(u8, creq, "Proxy-Authorization: Basic ") != null);
        assertTrue((try parseConnectResponse("HTTP/1.1 200 Connection Established\r\n\r\n")) == 200);
    }

    // 3. MultipartBuilder & LazyMultipartReader incremental streaming
    {
        let mb = try MultipartBuilder.withBoundary(alloc, "BOUND123");
        defer mb.deinit();
        try mb.text("user", "alice");
        const mf = try MultipartFile.init("avatar", "PNGDATA").withFilename("pic.png").withType("image/png");
        try mb.file(mf);
        let mp = try mb.build(alloc);
        defer mp.deinit();
        assertTrue(std.mem.indexOf(u8, mp.bytes(), "name=\"user\"") != null);
        assertTrue(std.mem.indexOf(u8, mp.bytes(), "filename=\"pic.png\"") != null);
        assertTrue(std.mem.indexOf(u8, mp.bytes(), "PNGDATA") != null);

        let lazy = try LazyMultipartReader.init(alloc, "BOUND123");
        defer lazy.deinit();
        try lazy.addText("user", "alice");
        try lazy.addBinary("avatar", "pic.png", "image/png", "PNGDATA");
        const streamed = try lazy.readAllAlloc(alloc);
        defer alloc.free(streamed);
        assertTrue(streamed.len == lazy.contentLength());
        assertTrue(std.mem.eql(u8, streamed, mp.bytes()));
    }

    // 4. Chunked transfer encoding + incremental BodyReader + Gzip stored compression
    {
        const payload = "The quick brown fox jumps over the lazy dog!";
        const chunked = try encodeChunkedAlloc(alloc, payload, 11);
        defer alloc.free(chunked);

        let decoder = ChunkedDecoder.init();
        const decoded = try decoder.decodeAlloc(alloc, chunked);
        defer alloc.free(decoded);
        assertTrue(std.mem.eql(u8, decoded, payload));

        let rb = ReadBuffer.init(alloc);
        defer rb.deinit();
        try rb.pushBytes(chunked);
        let br = BodyReader.initChunked();
        const drained = try br.readAllFromBufferAlloc(alloc, &rb);
        defer alloc.free(drained);
        assertTrue(br.isEof());
        assertTrue(std.mem.eql(u8, drained, payload));

        // Gzip roundtrip + CRC32 verification
        const gz = try encodeGzipStoredAlloc(alloc, payload);
        defer alloc.free(gz);
        let cr = CompressedReader.init(gz, parseContentEncoding("gzip"));
        const ungz = try cr.decodeAlloc(alloc);
        defer alloc.free(ungz);
        assertTrue(std.mem.eql(u8, ungz, payload));
    }

    // 5. Full Session + RequestBuilder + PreparedRequest + Redirect + Cross-Origin Auth Stripping + Charset decoding
    {
        let sess = Session.init(alloc);
        defer sess.deinit();
        try sess.header("X-Client", "atto-cp");

        let rb = try sess.post("http://origin.example/submit");
        defer rb.deinit();
        try rb.basicAuth("admin", "s3cr3t");
        try rb.jsonBytes("{\"ok\":true}");

        let prep = try rb.prepare(alloc);
        defer prep.deinit();
        assertTrue(prep.inspect().header(HEADER_AUTHORIZATION) != null);

        let mock = MockTransport { call_count: 0, saw_auth_on_second: false, saw_connect: false };
        let err_out = AttoError.ok();
        let resp = try executePrepared(alloc, &prep, unsafe { @ptrCast(&mock) }, mockExchange, &err_out);
        defer resp.deinit();

        assertTrue(mock.call_count == 2);
        assertTrue(!mock.saw_auth_on_second);
        assertTrue(resp.isSuccess());
        assertTrue(resp.status().asU16() == 200);
        const txt = try resp.textAlloc(alloc);
        defer alloc.free(txt);
        // ISO-8859-1 0xE9 -> UTF-8 "é" (0xC3 0xA9)
        assertTrue(std.mem.eql(u8, txt, "Hello Caf\xC3\xA9"));

        // CookieJar + CacheControl
        let jar = CookieJar.init(alloc);
        defer jar.deinit();
        if (sc := resp.headers.get("set-cookie")) {
            try jar.storeSetCookie(sc);
        }
        assertTrue(jar.len() == 1);
        const chdr_https = try jar.cookieHeaderAlloc(alloc, true);
        defer alloc.free(chdr_https);
        assertTrue(std.mem.eql(u8, chdr_https, "sid=xyz789"));
        const chdr_http = try jar.cookieHeaderAlloc(alloc, false);
        defer alloc.free(chdr_http);
        assertTrue(chdr_http.len == 0); // Secure cookie omitted over HTTP

        const cc = CacheControl.parse("public, max-age=3600, must-revalidate");
        assertTrue(cc.is_public and cc.must_revalidate and cc.max_age != null and cc.max_age.? == 3600);
    }

    // 6. Happy Eyeballs interleaving (V6, V4, V6, V4)
    {
        const cands: [4]SocketCandidate = [
            SocketCandidate { family: IpFamily.V4, addr: "1.1.1.1", port: 443 },
            SocketCandidate { family: IpFamily.V4, addr: "1.0.0.1", port: 443 },
            SocketCandidate { family: IpFamily.V6, addr: "2606:4700::1111", port: 443 },
            SocketCandidate { family: IpFamily.V6, addr: "2606:4700::1001", port: 443 },
        ];
        const ordered = try happyEyeballsInterleaveAlloc(alloc, cands[0..]);
        defer alloc.free(ordered);
        assertTrue(ordered.len == 4);
        assertTrue(ordered[0].family == IpFamily.V6);
        assertTrue(ordered[1].family == IpFamily.V4);
        assertTrue(ordered[2].family == IpFamily.V6);
        assertTrue(ordered[3].family == IpFamily.V4);
    }

    std.debug.print("PASS testPkgAttohttpc\n", .{});
}
