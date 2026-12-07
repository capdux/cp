import { cloneResponse } from "../../packages/clone-response/src/index.cp";
import { Response, HeaderInput, ResponseOptions } from "../../packages/responselike/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const hdrs: [2]HeaderInput = [
        HeaderInput{ name: "Content-Type", value: "application/json" },
        HeaderInput{ name: "X-Cache", value: "HIT" },
    ];
    let orig = try Response.init(alloc, ResponseOptions{
        status_code: 200,
        headers: &hdrs,
        body: "{\"ok\":true}",
        url: "https://example.com/api",
    });
    defer orig.deinit();

    let cloned = try cloneResponse(alloc, &orig);
    defer cloned.deinit();

    try std.testing.expectEqual(@as(u16, 200), cloned.status_code);
    try std.testing.expectEqualStrings("{\"ok\":true}", cloned.body);
    try std.testing.expectEqualStrings("https://example.com/api", cloned.url);
    try std.testing.expectEqualStrings("application/json", cloned.getHeader("content-type").?);
    try std.testing.expectEqualStrings("HIT", cloned.getHeader("x-cache").?);

    orig.status_code = 0;
    try std.testing.expectError(error.InvalidResponseStream, cloneResponse(alloc, &orig));
}
