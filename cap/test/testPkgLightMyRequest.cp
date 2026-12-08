const std = @import("std");
import {
    QueryParam,
    RequestCookie,
    FormData,
    HeaderPair,
    InjectOptions,
    InjectRequest,
    InjectResponse,
    CompletedResponse,
    cookiePathMatches,
    parseSetCookieHeader,
    isValidHttpMethod,
    isInjectionRequest,
    isInjectionResponse,
    doInject,
    inject,
    bindInject,
} from "../../packages/light-my-request/src/index.cp";

struct ServerState {
    hits: usize,
    last_method: []const u8,
    last_url: []const u8,
}

fn echoHandler(req: *InjectRequest, res: *InjectResponse, ctx_ptr: *anyopaque): !void {
    let st: *ServerState = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    st.hits += 1;

    try std.testing.expect(isInjectionRequest(req));
    try std.testing.expect(isInjectionResponse(res));

    if (std.mem.eql(u8, req.pathname, "/api/echo")) {
        const body_in = req.readAll();
        const hdrs: []const HeaderPair = [
            HeaderPair.init("Content-Type", "text/plain"),
            HeaderPair.init("Set-Cookie", "sid=xyz123; Path=/api; HttpOnly; Secure; Max-Age=3600; SameSite=Lax"),
            HeaderPair.init("Set-Cookie", "theme=dark; Path=/"),
        ];
        try res.writeHead(201, "Created", hdrs);
        if (cookie_hdr := req.headers.get("cookie")) {
            try res.setHeader("x-seen-cookie", cookie_hdr);
        }
        if (ct := req.headers.get("content-type")) {
            try res.setHeader("x-req-ct", ct);
        }
        try res.end(body_in);
        return;
    }

    if (std.mem.eql(u8, req.pathname, "/no-body")) {
        try res.writeHead(204, null, &.{});
        try res.end("should-be-ignored");
        return;
    }

    if (std.mem.eql(u8, req.pathname, "/trailers")) {
        try res.writeHead(200, null, &.{});
        let * = try res.write("chunk1-");
        let * = try res.write("chunk2");
        const tr: []const HeaderPair = [HeaderPair.init("X-Checksum", "abc999")];
        try res.addTrailers(tr);
        try res.end(null);
        return;
    }

    try res.writeHead(200, null, &.{});
    try res.end(req.url);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let state = ServerState { hits: 0, last_method: "", last_url: "" };

    // 1. Fluent Chain POST with JSON body, query params, RFC 6265 path-filtered cookies, and Set-Cookie response parsing
    let chain = try inject(alloc, echoHandler, &state, InjectOptions {});
    defer chain.deinit();
    let * = try chain.post("/api/echo?a=1");
    let * = try chain.queryParam("b", "two words");
    let * = try chain.header("X-Custom", "v1");
    let * = try chain.header("X-Custom", "v2");
    let * = try chain.header("Host", "api.example.com");
    let * = try chain.cookie(RequestCookie.withPath("token", "abc", "/api"));
    let * = try chain.cookie(RequestCookie.withPath("other", "nope", "/admin"));
    let * = try chain.jsonBody("{\"ok\":true}");

    let res1 = try chain.end();
    defer res1.deinit();

    try std.testing.expectEqual(@as(u16, 201), res1.status_code);
    try std.testing.expectEqualStrings("Created", res1.status_message);
    try std.testing.expectEqualStrings("{\"ok\":true}", res1.payload());
    try std.testing.expectEqualStrings("application/json", res1.header("x-req-ct").?);
    try std.testing.expectEqualStrings("token=abc", res1.header("x-seen-cookie").?);
    try std.testing.expectEqual(@as(usize, 2), res1.cookies.len);

    const sid_cookie = res1.cookie("sid").?;
    try std.testing.expectEqualStrings("xyz123", sid_cookie.value);
    try std.testing.expectEqualStrings("/api", sid_cookie.path.?);
    try std.testing.expect(sid_cookie.http_only);
    try std.testing.expect(sid_cookie.secure);
    try std.testing.expectEqual(@as(i64, 3600), sid_cookie.max_age.?);
    try std.testing.expectEqualStrings("Lax", sid_cookie.same_site.?);

    // 2. 204 No Content & HEAD suppress response body
    let res2 = try doInject(alloc, echoHandler, &state, InjectOptions.fromUrl("/no-body"));
    defer res2.deinit();
    try std.testing.expectEqual(@as(u16, 204), res2.status_code);
    try std.testing.expectEqual(@as(usize, 0), res2.raw_payload.len);

    let res_head = try doInject(alloc, echoHandler, &state, InjectOptions { url: "/hello", method: "HEAD" });
    defer res_head.deinit();
    try std.testing.expectEqual(@as(u16, 200), res_head.status_code);
    try std.testing.expectEqual(@as(usize, 0), res_head.raw_payload.len);

    // 3. Chunked writes + trailers
    let res3 = try doInject(alloc, echoHandler, &state, InjectOptions.fromUrl("/trailers"));
    defer res3.deinit();
    try std.testing.expectEqualStrings("chunk1-chunk2", res3.body());
    try std.testing.expectEqualStrings("abc999", res3.trailers.get("x-checksum").?);

    // 4. Multipart FormData upload
    let fd = FormData.init(alloc);
    defer fd.deinit();
    try fd.append("field1", "hello\nworld");
    try fd.appendFile("doc", "a.txt", "text/plain", "file-bytes");
    let res_fd = try doInject(alloc, echoHandler, &state, InjectOptions {
        url: "/api/echo",
        method: "POST",
        form_data: &fd,
    });
    defer res_fd.deinit();
    try std.testing.expect(std.mem.startsWith(u8, res_fd.header("x-req-ct").?, "multipart/form-data; boundary="));
    try std.testing.expect(std.mem.indexOf(u8, res_fd.payload(), "file-bytes") != null);

    // 5. bindInject with default headers & authority
    const def_hdrs: []const HeaderPair = [HeaderPair.init("X-Default", "bound")];
    const bound = bindInject(alloc, echoHandler, &state, InjectOptions {
        headers: def_hdrs,
        authority: "bound.local:8080",
    });
    let res_b = try bound.run(InjectOptions.fromUrl("/ping?k=v"));
    defer res_b.deinit();
    try std.testing.expectEqualStrings("/ping?k=v", res_b.payload());

    // 6. RFC 6265 cookiePathMatches & method validator
    try std.testing.expect(cookiePathMatches("/api", "/api"));
    try std.testing.expect(cookiePathMatches("/api", "/api/v1"));
    try std.testing.expect(!cookiePathMatches("/api", "/apiv2"));
    try std.testing.expect(isValidHttpMethod("GET"));
    try std.testing.expect(isValidHttpMethod("query"));
    try std.testing.expect(!isValidHttpMethod("INVALID_VERB"));

    let parsed_c = (try parseSetCookieHeader(alloc, "a=1; HttpOnly")).?;
    defer parsed_c.deinit(alloc);
    try std.testing.expect(parsed_c.http_only);
    try std.testing.expectEqual(@as(usize, 6), state.hits);
}
