import {
    NeedleClient,
    NeedleOptions,
    NeedleRequest,
    NeedleResponse,
    AuthMode,
    BodyKind,
    Charset,
    QueryPair,
    MultipartPart,
    basicAuthHeader,
    parseDigestChallenge,
    generateDigestHeader,
    readCookies,
    writeCookies,
    buildQueryString,
    buildMultipart,
    extractCharset,
    decodeCharset,
    resolveRedirectUrl,
} from "../../packages/needle/src/index.cp";
const std = @import("std");

fn mockNeedleServer(alloc: std.mem.Allocator, req: *const NeedleRequest, res: *NeedleResponse, ctx: usize): anyerror!void {
    * = ctx;
    if (std.mem.eql(u8, req.url, "http://api.test/protected")) {
        if (auth := req.getHeader("Authorization")) {
            if (std.mem.startsWith(u8, auth, "Digest ")) {
                res.status_code = 200;
                try res.addHeader("Content-Type", "application/json; charset=utf-8");
                try res.setRaw("{\"ok\":true}");
                return;
            }
        }
        res.status_code = 401;
        try res.addHeader(
            "WWW-Authenticate",
            "Digest realm=\"testrealm@host.com\", qop=\"auth\", nonce=\"dcd98b7102dd2f0e8b11d0f600bfb0c093\", opaque=\"5ccc069c403ebaf9f0171e9517f40e41\"",
        );
        try res.setRaw("unauthorized");
        return;
    }

    if (std.mem.eql(u8, req.url, "http://api.test/step1")) {
        res.status_code = 302;
        try res.addHeader("Location", "/step2");
        try res.addHeader("Set-Cookie", "session=abc123; Path=/; HttpOnly");
        return;
    }

    if (std.mem.eql(u8, req.url, "http://api.test/step2")) {
        const cookie = req.getHeader("Cookie") orelse "";
        const referer_hdr = req.getHeader("Referer") orelse "";
        res.status_code = 200;
        try res.addHeader("Content-Type", "text/plain; charset=iso-8859-1");
        const out = try std.fmt.allocPrint(alloc, "cookie={s}|ref={s}|caf\xe9", .{ cookie, referer_hdr });
        defer alloc.free(out);
        try res.setRaw(out);
        return;
    }

    if (std.mem.eql(u8, req.url, "http://api.test/echo")) {
        res.status_code = 201;
        try res.addHeader("Content-Type", "text/plain");
        try res.setRaw(req.body.items);
        return;
    }

    res.status_code = 404;
    try res.setRaw("not found");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Basic & Digest Auth
    const basic = try basicAuthHeader(alloc, "user", "pass");
    defer alloc.free(basic);
    try std.testing.expectEqualStrings("Basic dXNlcjpwYXNz", basic);

    const ch = parseDigestChallenge("Digest realm=\"myrealm\", nonce=\"abc\", qop=\"auth\", opaque=\"op1\"");
    try std.testing.expectEqualStrings("myrealm", ch.realm);
    try std.testing.expectEqualStrings("abc", ch.nonce);
    try std.testing.expectEqualStrings("op1", ch.opaque_val.?);

    const dg = try generateDigestHeader(
        alloc,
        "Digest realm=\"myrealm\", nonce=\"abc\", qop=\"auth\"",
        "Mufasa",
        "Circle Of Life",
        "GET",
        "/dir/index.html",
        "0a4f113b",
        0,
    );
    defer alloc.free(dg);
    try std.testing.expect(std.mem.startsWith(u8, dg, "Digest username=\"Mufasa\""));
    try std.testing.expect(std.mem.indexOf(u8, dg, "nc=00000001") != null);

    // 2. Cookies
    const sc: [2][]const u8 = [ "a=1; Path=/", "b=hello%20world; Secure" ];
    let cmap = try readCookies(alloc, &sc);
    defer cmap.deinit();
    try std.testing.expectEqualStrings("1", cmap.get("a").?);
    try std.testing.expectEqualStrings("hello world", cmap.get("b").?);
    const chdr = try writeCookies(alloc, &cmap, true);
    defer alloc.free(chdr);
    try std.testing.expectEqualStrings("a=1; b=hello%20world", chdr);

    // 3. Querystring & Multipart
    const pairs: [2]QueryPair = [
        QueryPair{ .key = "q", .value = "hello world" },
        QueryPair{ .key = "empty", .value = null },
    ];
    const qs = try buildQueryString(alloc, &pairs);
    defer alloc.free(qs);
    try std.testing.expectEqualStrings("q=hello%20world&empty=", qs);

    const parts: [2]MultipartPart = [
        MultipartPart{ .name = "field1", .value = "val1" },
        MultipartPart{ .name = "file1", .value = "RAW", .filename = "a.bin", .content_type = "application/octet-stream", .is_binary = true },
    ];
    const mp = try buildMultipart(alloc, &parts, "BOUND123");
    defer alloc.free(mp);
    try std.testing.expect(std.mem.indexOf(u8, mp, "--BOUND123\r\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, mp, "filename=\"a.bin\"") != null);
    try std.testing.expect(std.mem.endsWith(u8, mp, "--BOUND123--"));

    // 4. Charset decoding & redirect resolution
    try std.testing.expectEqual(Charset.Latin1, extractCharset("text/html; charset=ISO-8859-1"));
    const decoded = try decodeCharset(alloc, "caf\xe9", Charset.Latin1);
    defer alloc.free(decoded);
    try std.testing.expectEqualStrings("caf\xc3\xa9", decoded);

    const resolved = try resolveRedirectUrl(alloc, "https://example.com/a/b", "/c?x=1");
    defer alloc.free(resolved);
    try std.testing.expectEqualStrings("https://example.com/c?x=1", resolved);

    // 5. Full NeedleClient: Digest 401 auto-retry + Redirect + Cookie + Latin1 transcoding + POST
    let client = NeedleClient.init(alloc);
    defer client.deinit();
    client.setTransport(&mockNeedleServer, 0);

    let r_auth = try client.get("api.test/protected", NeedleOptions{
        .username = "alice",
        .password = "secret",
        .auth = AuthMode.Auto,
    });
    defer r_auth.deinit();
    try std.testing.expectEqual(@as(u16, 200), r_auth.status_code);
    try std.testing.expectEqual(BodyKind.Json, r_auth.body_kind);
    try std.testing.expectEqualStrings("{\"ok\":true}", r_auth.body);

    let r_redir = try client.get("http://api.test/step1", NeedleOptions{
        .follow_max = 3,
        .follow_set_cookies = true,
        .follow_set_referer = true,
    });
    defer r_redir.deinit();
    try std.testing.expectEqual(@as(u16, 200), r_redir.status_code);
    try std.testing.expectEqual(@as(u8, 1), r_redir.redirects_followed);
    try std.testing.expect(std.mem.indexOf(u8, r_redir.body, "session=abc123") != null);
    try std.testing.expect(std.mem.indexOf(u8, r_redir.body, "http://api.test/step1") != null);
    try std.testing.expect(std.mem.indexOf(u8, r_redir.body, "caf\xc3\xa9") != null);

    let r_post = try client.postForm("http://api.test/echo", &pairs, NeedleOptions{});
    defer r_post.deinit();
    try std.testing.expectEqual(@as(u16, 201), r_post.status_code);
    try std.testing.expectEqualStrings("q=hello%20world&empty=", r_post.body);
}
