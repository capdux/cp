import {
    request,
    agent,
    HttpMethod,
    RequestData,
    ResponseData,
    SupertestError,
    CookieAssertion,
    CookieOptions,
    signCookieValue,
    unsignCookieValue,
} from "../../packages/supertest/src/index.cp";
const std = @import("std");

fn mockApp(alloc: std.mem.Allocator, req: *const RequestData, res: *ResponseData, ctx: usize): anyerror!void {
    * = ctx;
    if (std.mem.eql(u8, req.url, "/users?role=admin") and req.method == HttpMethod.GET) {
        res.status = 200;
        try res.addHeader("Content-Type", "application/json; charset=utf-8");
        try res.addHeader("X-Powered-By", "cp-supertest");
        try res.setBody("{\"users\":[\"alice\"]}");
        return;
    }
    if (std.mem.eql(u8, req.url, "/login") and req.method == HttpMethod.POST) {
        const signed = try signCookieValue(alloc, "user42", "my-secret");
        defer alloc.free(signed);
        const cookie_hdr = try std.fmt.allocPrint(alloc, "sid={s}; Path=/; HttpOnly; Secure; SameSite=Strict", .{signed});
        defer alloc.free(cookie_hdr);
        res.status = 200;
        try res.addHeader("Set-Cookie", cookie_hdr);
        try res.addHeader("Set-Cookie", "theme=dark; Path=/");
        try res.setBody("logged-in");
        return;
    }
    if (std.mem.eql(u8, req.url, "/me") and req.method == HttpMethod.GET) {
        const cookie = req.getHeader("Cookie") orelse "";
        const host = req.getHeader("Host") orelse "";
        res.status = 200;
        const body = try std.fmt.allocPrint(alloc, "host={s};cookie={s}", .{ host, cookie });
        defer alloc.free(body);
        try res.setBody(body);
        return;
    }
    if (std.mem.eql(u8, req.url, "/old")) {
        res.status = 302;
        try res.addHeader("Location", "/new");
        return;
    }
    if (std.mem.eql(u8, req.url, "/new")) {
        res.status = 200;
        try res.setBody("arrived");
        return;
    }
    res.status = 404;
    try res.setBody("not found");
}

fn checkJsonBody(res: *const ResponseData, ctx: usize): anyerror!void {
    * = ctx;
    try std.testing.expect(std.mem.indexOf(u8, res.text(), "alice") != null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Basic GET + query + header/body/custom expectations
    const st = request(alloc, &mockApp, 0);
    let t1 = try st.get("/users");
    defer t1.deinit();
    * = try t1.query("role", "admin");
    * = try t1.accept("json");
    * = try t1.expectStatus(200);
    * = try t1.expectHeaderContains("Content-Type", "application/json");
    * = try t1.expectHeader("X-Powered-By", "cp-supertest");
    * = try t1.expectBodyContains("alice");
    * = try t1.expectFn(&checkJsonBody, 0);
    let r1 = try t1.end();
    defer r1.deinit();
    try std.testing.expect(r1.isOk());

    // 2. Signed cookie assertion + CookieAssertion
    const signed = try signCookieValue(alloc, "hello", "k1");
    defer alloc.free(signed);
    const unsigned = (try unsignCookieValue(alloc, signed, "k1")).?;
    defer alloc.free(unsigned);
    try std.testing.expectEqualStrings("hello", unsigned);
    try std.testing.expect((try unsignCookieValue(alloc, signed, "wrong")) == null);

    let ca = CookieAssertion.init(alloc);
    defer ca.deinit();
    try ca.addSecret("my-secret");
    try ca.setSigned("sid", "user42", CookieOptions{
        .path = "/",
        .http_only = true,
        .secure = true,
        .same_site = "Strict",
    });
    try ca.set("theme", "dark", CookieOptions{ .path = "/" });
    try ca.notSet("missing_cookie");

    // 3. Stateful TestAgent persisting cookies and Host header
    let ag = agent(alloc, &mockApp, 0);
    defer ag.deinit();
    * = try ag.host("api.example.com");

    let login_t = try ag.post("/login");
    defer login_t.deinit();
    * = try login_t.expectStatus(200);
    * = try login_t.expectCookies(&ca);
    let login_r = try login_t.end();
    defer login_r.deinit();

    let me_t = try ag.get("/me");
    defer me_t.deinit();
    * = try me_t.expectStatus(200);
    * = try me_t.expectBodyContains("host=api.example.com");
    * = try me_t.expectBodyContains("theme=dark");
    let me_r = try me_t.end();
    defer me_r.deinit();

    // 4. Redirect following
    let redir_t = try st.get("/old");
    defer redir_t.deinit();
    * = redir_t.redirects(2);
    * = try redir_t.expectStatus(200);
    * = try redir_t.expectBody("arrived");
    let redir_r = try redir_t.end();
    defer redir_r.deinit();

    // 5. Negative assertion error reporting
    let fail_t = try st.get("/missing");
    defer fail_t.deinit();
    * = try fail_t.expectStatus(200);
    try std.testing.expectError(SupertestError.StatusMismatch, fail_t.end());
    try std.testing.expect(std.mem.indexOf(u8, fail_t.lastErrorDetail(), "404") != null);
}
