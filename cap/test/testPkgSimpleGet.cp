import { normalizeRequest, applyRedirect, RequestOptions } from "../../packages/simple-get/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    let req = try normalizeRequest(alloc, RequestOptions{
        url: "https://api.example.com:443/v1/items",
        body: "{\"x\":1}",
        json: true,
        max_redirects: 2,
    });
    defer req.deinit(alloc);

    try std.testing.expectEqualStrings("POST", req.method);
    try std.testing.expectEqualStrings("https:", req.protocol);
    try std.testing.expectEqualStrings("api.example.com", req.hostname);
    try std.testing.expectEqualStrings("/v1/items", req.path);
    try std.testing.expectEqualStrings("application/json", req.getHeader("content-type").?);
    try std.testing.expectEqualStrings("application/json", req.getHeader("accept").?);

    // Cross-host 302 redirect strips cookie & authorization and converts POST -> GET
    try req.setHeader(alloc, "cookie", "sid=secret");
    try req.setHeader(alloc, "authorization", "Bearer tok");
    try applyRedirect(alloc, &req, 302, "https://other.example.org/new");
    try std.testing.expectEqualStrings("GET", req.method);
    try std.testing.expectEqualStrings("other.example.org", req.hostname);
    try std.testing.expectEqualStrings("/new", req.path);
    try std.testing.expect(req.getHeader("cookie") == null);
    try std.testing.expect(req.getHeader("authorization") == null);
    try std.testing.expect(req.getHeader("content-type") == null);

    try applyRedirect(alloc, &req, 301, "/final");
    try std.testing.expectError(error.TooManyRedirects, applyRedirect(alloc, &req, 301, "/loop"));
}
