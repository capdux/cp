import { createServer, Request, Response, NextResult, getProtohost, extractPathname } from "../../packages/connect/src/index.cp";
const std = @import("std");

fn loggerMw(alloc: std.mem.Allocator, req: *Request, res: *Response): !NextResult {
    try res.write(alloc, "[log:");
    try res.write(alloc, req.url);
    try res.write(alloc, "]");
    return NextResult.next();
}

fn adminMw(alloc: std.mem.Allocator, req: *Request, res: *Response): !NextResult {
    try res.end(alloc, req.url);
    return NextResult.done();
}

fn failMw(_: std.mem.Allocator, _: *Request, _: *Response): !NextResult {
    return NextResult.fail("boom");
}

fn errHandler(alloc: std.mem.Allocator, err_msg: []const u8, _: *Request, res: *Response): !NextResult {
    res.status_code = 502;
    try res.end(alloc, err_msg);
    return NextResult.done();
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expectEqualStrings("http://example.com", getProtohost("http://example.com/a/b").?);
    try std.testing.expect(getProtohost("/local/path") == null);
    try std.testing.expectEqualStrings("/a/b", extractPathname("http://example.com/a/b?x=1"));

    let app = createServer();
    defer app.deinit(alloc);
    try app.use(alloc, "/", loggerMw);
    try app.use(alloc, "/admin", adminMw);
    try app.use(alloc, "/fail", failMw);
    try app.useError(alloc, "/", errHandler);

    // Mounted route strips /admin prefix
    let req1 = Request{ url: "/admin/settings", original_url: "" };
    let res1 = Response.init();
    defer res1.deinit(alloc);
    * = try app.handle(alloc, &req1, &res1);
    try std.testing.expectEqualStrings("[log:/admin/settings]/settings", res1.body.items);
    try std.testing.expectEqualStrings("/admin/settings", req1.url);

    // Non-border route "/administrator" does NOT match "/admin"
    let req2 = Request{ url: "/administrator", original_url: "" };
    let res2 = Response.init();
    defer res2.deinit(alloc);
    * = try app.handle(alloc, &req2, &res2);
    try std.testing.expectEqual(@as(u16, 404), res2.status_code);

    // Error propagation reaches error handler
    let req3 = Request{ url: "/fail", original_url: "" };
    let res3 = Response.init();
    defer res3.deinit(alloc);
    * = try app.handle(alloc, &req3, &res3);
    try std.testing.expectEqual(@as(u16, 502), res3.status_code);
    try std.testing.expect(std.mem.endsWith(u8, res3.body.items, "boom"));
}
