// cap/test/testPkgMockito.cp — Comprehensive tests for `mockito`
const std = @import("std");
import { expect } from "cap:test";
import {
    Server,
    ServerOpts,
    ServerPool,
    Mock,
    Matcher,
    Request,
    ResolvedResponse,
    ErrorKind,
    Error,
    isValidHeaderName,
    isValidStatusCode,
    compare,
    regexIsMatch,
    urlDecodeComponent,
} from "mockito";

fn dynamicStatus(req: *const Request): u16 {
    if (req.hasHeader("x-created")) return 201;
    return 200;
}

fn dynamicHeader(alloc: std.mem.Allocator, req: *const Request): ![]u8 {
    return std.fmt.allocPrint(alloc, "echo-{s}", .{req.path()});
}

fn dynamicBody(alloc: std.mem.Allocator, req: *const Request): ![]u8 {
    return std.fmt.allocPrint(alloc, "method={s},path={s}", .{ req.method(), req.path() });
}

fn customReqPredicate(req: *const Request): bool {
    return std.mem.startsWith(u8, req.path(), "/api/");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Basic GET mock, status, header, body, assertion
    {
        let server = Server.new(alloc)?;
        defer server.deinit();

        const u = server.url(alloc)?;
        defer alloc.free(u);
        expect(std.mem.startsWith(u8, u, "http://127.0.0.1:"));

        let m = server.mockExact("GET", "/hello")?;
        defer m.deinit();
        * = m.withStatus(201)?;
        * = m.withHeader("content-type", "text/plain")?;
        * = m.withBody("world")?;
        * = m.create()?;

        expect(!m.matched());

        let req = Request.init(alloc, "GET", "/hello", "")?;
        defer req.deinit();
        let resp = server.handleRequest(alloc, &req)?;
        defer resp.deinit();

        expect(resp.status == 201);
        expect(std.mem.eql(u8, resp.body, "world"));
        expect(std.mem.eql(u8, resp.headerValue("content-type").?, "text/plain"));
        expect(m.matched());
        m.assert()?;
    }

    // 2. Regex, JSON, PartialJson, UrlEncoded, Missing, AnyOf, AllOf matchers
    {
        expect(regexIsMatch("^/users/[0-9]+$", "/users/42"));
        expect(!regexIsMatch("^/users/[0-9]+$", "/users/abc"));
        expect(regexIsMatch("foo|bar", "hello bar world"));

        let server = Server.new(alloc)?;
        defer server.deinit();

        // Regex path + UrlEncoded query + PartialJson body + Missing header
        let m = server.mock("POST", Matcher.fromRegex(alloc, "^/items/\\d+$")?)?;
        defer m.deinit();
        * = m.matchQuery(Matcher.fromUrlEncoded(alloc, "tag", "hello world")?)?;
        * = m.matchHeader("x-forbidden", .missing)?;
        * = m.matchHeaderExact("x-auth", "secret")?;
        * = m.matchBody(Matcher.fromPartialJsonString(alloc, "{\"name\":\"widget\"}")?);
        * = m.withStatus(200)?;
        * = m.withBody("matched-json")?;
        * = m.create()?;

        let req = Request.init(alloc, "POST", "/items/99?tag=hello+world&extra=1", "{\"name\":\"widget\",\"count\":5}")?;
        defer req.deinit();
        req.addHeader("X-Auth", "secret")?;

        let resp = server.handleRequest(alloc, &req)?;
        defer resp.deinit();
        expect(resp.status == 200);
        expect(std.mem.eql(u8, resp.body, "matched-json"));
        m.assert()?;

        // Request with forbidden header -> 501 unmatched
        let bad_req = Request.init(alloc, "POST", "/items/99?tag=hello+world", "{\"name\":\"widget\"}")?;
        defer bad_req.deinit();
        bad_req.addHeader("x-auth", "secret")?;
        bad_req.addHeader("x-forbidden", "yes")?;
        let resp2 = server.handleRequest(alloc, &bad_req)?;
        defer resp2.deinit();
        expect(resp2.status == 501);
        expect(server.unmatchedCount() == 1);
    }

    // 3. Exact JSON (key-order independent) & Binary matcher
    {
        let server = Server.new(alloc)?;
        defer server.deinit();

        let m1 = server.mockExact("PUT", "/json")?;
        defer m1.deinit();
        * = m1.matchBody(Matcher.fromJsonString(alloc, "{\"a\":1,\"b\":[true,null]}")?);
        * = m1.withBody("ok-json")?;
        * = m1.create()?;

        let req1 = Request.init(alloc, "PUT", "/json", "{\"b\":[true,null],\"a\":1}")?;
        defer req1.deinit();
        let r1 = server.handleRequest(alloc, &req1)?;
        defer r1.deinit();
        expect(r1.status == 200 and std.mem.eql(u8, r1.body, "ok-json"));

        const bin_payload: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
        let m2 = server.mockExact("POST", "/bin")?;
        defer m2.deinit();
        * = m2.matchBody(Matcher.fromBinary(alloc, &bin_payload)?);
        * = m2.withBody("ok-bin")?;
        * = m2.create()?;

        let req2 = Request.init(alloc, "POST", "/bin", &bin_payload)?;
        defer req2.deinit();
        let r2 = server.handleRequest(alloc, &req2)?;
        defer r2.deinit();
        expect(r2.status == 200 and std.mem.eql(u8, r2.body, "ok-bin"));
    }

    // 4. Dynamic status/header/body callbacks + custom request matcher + HTTP/1.1 wire round-trip
    {
        let server = Server.new(alloc)?;
        defer server.deinit();

        let m = server.mock("GET", .any)?;
        defer m.deinit();
        * = m.matchRequest(customReqPredicate);
        * = m.withStatusFromRequest(dynamicStatus);
        * = m.withHeaderFromRequest("x-echo", dynamicHeader)?;
        * = m.withBodyFromRequest(dynamicBody);
        * = m.expectAtLeast(1).expectAtMost(3);
        * = m.create()?;

        const raw_http = "GET /api/v1/ping HTTP/1.1\r\nHost: localhost\r\nX-Created: 1\r\nContent-Length: 0\r\n\r\n";
        const wire_resp = server.handleRawHttp1(alloc, raw_http)?;
        defer alloc.free(wire_resp);
        expect(std.mem.indexOf(u8, wire_resp, "HTTP/1.1 201 Created\r\n") != null);
        expect(std.mem.indexOf(u8, wire_resp, "x-echo: echo-/api/v1/ping\r\n") != null);
        expect(std.mem.indexOf(u8, wire_resp, "method=GET,path=/api/v1/ping") != null);
        m.assert()?;
    }

    // 5. Chunked response + AssertionReport diff + ServerPool recycling
    {
        let pool = ServerPool.init(alloc, 2);
        defer pool.deinit();

        let g1 = pool.acquire()?;
        expect(pool.activeCount() == 1);

        let m = g1.server().mockExact("GET", "/stream")?;
        defer m.deinit();
        const chunks: [2][]const u8 = .{ "hello ", "chunked" };
        * = m.withChunkedBody(&chunks)?;
        * = m.create()?;

        let req = Request.init(alloc, "GET", "/stream", "")?;
        defer req.deinit();
        let resp = g1.server().handleRequest(alloc, &req)?;
        defer resp.deinit();
        expect(resp.is_chunked);
        expect(std.mem.eql(u8, resp.body, "hello chunked"));
        const wire = resp.toHttp1Bytes(alloc)?;
        defer alloc.free(wire);
        expect(std.mem.indexOf(u8, wire, "transfer-encoding: chunked\r\n") != null);

        // Unmatched mock generates diff report
        let m_miss = g1.server().mockExact("DELETE", "/never")?;
        defer m_miss.deinit();
        * = m_miss.create()?;
        let rep = m_miss.assertReport(alloc)?;
        defer rep.deinit();
        expect(!rep.passed);
        expect(std.mem.indexOf(u8, rep.message, "Expected hit(s) not satisfied") != null);

        g1.release();
        expect(pool.activeCount() == 0);
        expect(pool.availableCount() == 1);

        // Diff helper & error validation
        const d = compare(alloc, "GET /a\r\n", "GET /b\r\n")?;
        defer alloc.free(d);
        expect(std.mem.indexOf(u8, d, "- GET /a") != null);
        expect(std.mem.indexOf(u8, d, "+ GET /b") != null);
        expect(isValidHeaderName("x-custom-1"));
        expect(!isValidHeaderName("bad header"));
        expect(isValidStatusCode(404));
        expect(!isValidStatusCode(99));
    }
}
