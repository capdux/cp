import {
    TinyHttpError,
    HTTPVersion,
    Method,
    MethodKind,
    StatusCode,
    Header,
    TransferEncoding,
    formatHttpDateFromEpoch,
    ByteBuffer,
    EqualReader,
    FusedReader,
    SequentialReader,
    decodeChunked,
    encodeChunked,
    MessagesQueue,
    CustomStream,
    TaskPool,
    SslBackend,
    SslConfig,
    SslContext,
    SocketAddr,
    Connection,
    tcpConnect,
    Response,
    Request,
    parseRequestFromBytes,
    ClientConnection,
    TestRequest,
    Server,
    HeaderList,
    splitPathAndQuery,
    percentDecode,
    findQueryParam,
    parseByteRange,
    ContentEncoding,
    negotiateContentEncoding,
    findCookie,
    parseHttpDate,
    guessContentType,
} from "../../packages/tiny-http/src/index.cp";
const std = @import("std");

let TASK_SUM: usize = 0;
fn addToTaskSum(val: usize) {
    TASK_SUM += val;
}

fn echoHandler(alloc: std.mem.Allocator, req: *Request): !Response {
    if (std.mem.eql(u8, req.getUrl(), "/hello")) {
        let r = try Response.fromString(alloc, "Hello, tiny-http!");
        try r.addHeaderBytes("X-Server", "cp-tiny-http");
        return r;
    }
    if (std.mem.eql(u8, req.getUrl(), "/echo")) {
        let r = try Response.fromData(alloc, req.bodyBytes());
        r.setStatusCode(201);
        return r;
    }
    return Response.empty(alloc, 404);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Common types: HTTPVersion, Method, StatusCode, Header, RFC 7231 Date
    {
        const v11 = try HTTPVersion.parse("HTTP/1.1");
        try std.testing.expect(v11.eql(HTTPVersion.http11()));
        try std.testing.expect(v11.isAtLeast(1, 0));

        const m_post = try Method.fromStr("POST");
        try std.testing.expectEqual(MethodKind.Post, m_post.kind);
        try std.testing.expect(!m_post.isIdempotent());
        const m_custom = try Method.fromStr("PROPFIND");
        try std.testing.expectEqualStrings("PROPFIND", m_custom.asStr());

        try std.testing.expectEqualStrings("Not Found", StatusCode.init(404).defaultReasonPhrase());
        try std.testing.expect(StatusCode.init(204).forbidsBody());
        try std.testing.expect(!StatusCode.init(200).forbidsBody());

        let hdr = try Header.fromStr(alloc, "Content-Type: application/json");
        defer hdr.deinit(alloc);
        try std.testing.expect(hdr.field.equiv("content-type"));
        try std.testing.expectEqualStrings("application/json", hdr.value);

        const epoch0 = try formatHttpDateFromEpoch(alloc, 0);
        defer alloc.free(epoch0);
        try std.testing.expectEqualStrings("Thu, 01 Jan 1970 00:00:00 GMT", epoch0);
    }

    // 2. Util readers: EqualReader, FusedReader, SequentialReader, Chunked encode/decode
    {
        let eq = EqualReader.init("abcdef", 4);
        let out: [8]u8 = undefined;
        const n = try eq.read(out[0..8]);
        try std.testing.expectEqual(@as(usize, 4), n);
        try std.testing.expectEqualStrings("abcd", out[0..4]);
        try std.testing.expect(eq.isFinished());

        let fr = FusedReader.init("hi");
        try std.testing.expectEqual(@as(usize, 2), fr.read(out[0..8]));
        try std.testing.expect(fr.isFused());
        try std.testing.expectEqual(@as(usize, 0), fr.read(out[0..8]));

        let sr = SequentialReader.init();
        try sr.addSegment("foo");
        try sr.addSegment("bar");
        try std.testing.expectEqual(@as(usize, 3), sr.read(out[0..8]));
        try std.testing.expectEqualStrings("foo", out[0..3]);
        try std.testing.expectEqual(@as(usize, 3), sr.read(out[0..8]));
        try std.testing.expectEqualStrings("bar", out[0..3]);

        let encoded = ByteBuffer.init(alloc);
        defer encoded.deinit();
        try encodeChunked(alloc, "Hello chunked world!", 5, &encoded);
        let decoded = try decodeChunked(alloc, encoded.asSlice());
        defer decoded.deinit();
        try std.testing.expectEqualStrings("Hello chunked world!", decoded.decoded.asSlice());
    }

    // 3. MessagesQueue + TaskPool + SslConfig
    {
        let q = try MessagesQueue(u32).init(alloc, 8);
        defer q.deinit();
        try q.push(10);
        try q.push(20);
        try std.testing.expectEqual(@as(u32, 10), q.tryPop().?);
        try std.testing.expectEqual(@as(u32, 20), q.tryPop().?);
        try std.testing.expect(q.tryPop() == null);

        TASK_SUM = 0;
        let pool = try TaskPool.init(alloc, 8);
        defer pool.deinit();
        try pool.spawn(addToTaskSum, 15);
        try pool.spawn(addToTaskSum, 27);
        try std.testing.expectEqual(@as(usize, 2), pool.drainAll());
        try std.testing.expectEqual(@as(usize, 42), TASK_SUM);

        const ssl_cfg = SslConfig.init(
            "-----BEGIN CERTIFICATE-----\nMIIB\n-----END CERTIFICATE-----",
            "-----BEGIN PRIVATE KEY-----\nMIIE\n-----END PRIVATE KEY-----",
        ).withBackend(SslBackend.OpenSsl);
        const ssl_ctx = try SslContext.init(ssl_cfg);
        try std.testing.expect(ssl_ctx.isSecure());
        try std.testing.expectEqualStrings("openssl", ssl_ctx.backendName());
    }

    // 4. TestRequest -> raw HTTP bytes -> ClientConnection (chunked + keep-alive + response serialization)
    {
        let tr1 = TestRequest.new(alloc);
        defer tr1.deinit();
        tr1.withMethod(Method.post());
        tr1.withPath("/echo");
        try tr1.withHeader("X-Test", "1");
        try tr1.withBody("payload-chunked-123");
        tr1.withChunked();

        let raw1 = try tr1.intoRawHttpBytes();
        defer raw1.deinit();

        let tr2 = TestRequest.new(alloc);
        defer tr2.deinit();
        tr2.withMethod(Method.get());
        tr2.withPath("/hello");
        try tr2.withHeader("Connection", "close");
        let raw2 = try tr2.intoRawHttpBytes();
        defer raw2.deinit();

        let combined = ByteBuffer.init(alloc);
        defer combined.deinit();
        try combined.appendSlice(raw1.asSlice());
        try combined.appendSlice(raw2.asSlice());

        let cs = try CustomStream.fromIncoming(alloc, combined.asSlice());
        let conn = Connection.fromCustom(cs, SocketAddr.localhost(12345));
        let client = ClientConnection.init(alloc, conn, false);
        defer client.deinit();

        // Request 1 (chunked POST)
        let req1 = (try client.readNextRequest()).?;
        defer req1.deinit();
        try std.testing.expectEqualStrings("/echo", req1.getUrl());
        try std.testing.expectEqualStrings("payload-chunked-123", req1.bodyBytes());
        let resp1 = try echoHandler(alloc, &req1);
        defer resp1.deinit();
        try req1.respond(&resp1);

        // Request 2 (keep-alive reused connection, then Connection: close)
        let req2 = (try client.readNextRequest()).?;
        defer req2.deinit();
        try std.testing.expectEqualStrings("/hello", req2.getUrl());
        let resp2 = try echoHandler(alloc, &req2);
        defer resp2.deinit();
        try req2.respond(&resp2);

        const written = client.conn.custom.?.writtenBytes();
        try std.testing.expect(std.mem.indexOf(u8, written, "HTTP/1.1 201 Created\r\n") != null);
        try std.testing.expect(std.mem.indexOf(u8, written, "payload-chunked-123") != null);
        try std.testing.expect(std.mem.indexOf(u8, written, "HTTP/1.1 200 OK\r\n") != null);
        try std.testing.expect(std.mem.indexOf(u8, written, "Hello, tiny-http!") != null);
    }

    // 5. Real TCP loopback Server + Client roundtrip on ephemeral port
    {
        let srv = try Server.http(alloc, "127.0.0.1:0");
        defer srv.deinit();
        const bound = srv.serverAddr();
        try std.testing.expect(bound.port > 0);

        let cli_sock = try tcpConnect(bound);
        defer cli_sock.close();
        try cli_sock.writeAll("GET /hello HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");

        const served = try srv.handleOneConnection(1000, echoHandler);
        try std.testing.expectEqual(@as(usize, 1), served);
        try std.testing.expectEqual(@as(usize, 1), srv.requestsServed());

        let rbuf: [1024]u8 = undefined;
        const rn = try cli_sock.read(rbuf[0..1024]);
        const resp_txt = rbuf[0..rn];
        try std.testing.expect(std.mem.startsWith(u8, resp_txt, "HTTP/1.1 200 OK\r\n"));
        try std.testing.expect(std.mem.indexOf(u8, resp_txt, "Hello, tiny-http!") != null);
    }

    // 6. HTTP/1.1 extensions: HeaderList, query/percent decoding, ByteRange, Accept-Encoding, Cookie, HttpDate, MIME
    {
        let hl = HeaderList.init(alloc);
        defer hl.deinit();
        try hl.append("X-Foo", "one");
        try hl.append("x-foo", "two");
        try std.testing.expectEqual(@as(usize, 2), hl.countMatching("X-FOO"));
        try hl.set("X-Foo", "replaced");
        try std.testing.expectEqual(@as(usize, 1), hl.countMatching("x-foo"));
        try std.testing.expectEqualStrings("replaced", hl.get("X-Foo").?);

        const pq = splitPathAndQuery("/search?q=hello+world&page=2");
        try std.testing.expectEqualStrings("/search", pq.path);
        const q_raw = findQueryParam(pq.query.?, "q").?;
        const q_dec = try percentDecode(alloc, q_raw, true);
        defer alloc.free(q_dec);
        try std.testing.expectEqualStrings("hello world", q_dec);

        const rng = parseByteRange("bytes=10-19", 100).?;
        try std.testing.expectEqual(@as(usize, 10), rng.length());
        const cr = try rng.formatContentRange(alloc, 100);
        defer alloc.free(cr);
        try std.testing.expectEqualStrings("bytes 10-19/100", cr);

        try std.testing.expectEqual(ContentEncoding.Brotli, negotiateContentEncoding("gzip, deflate, br"));
        try std.testing.expectEqualStrings("abc123", findCookie("theme=dark; session=abc123", "session").?);
        const dp = parseHttpDate("Thu, 01 Jan 1970 00:00:00 GMT").?;
        try std.testing.expectEqual(@as(u16, 1970), dp.year);
        try std.testing.expectEqual(@as(u8, 1), dp.month);
        try std.testing.expectEqualStrings("application/json; charset=UTF-8", guessContentType("data.json"));
    }
}
