// Unit tests for packages/flru (npm/flru@1.0.2)
const std = @import("std");
import { Flru } from "../../packages/flru/src/index.cp";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    let cache = Flru(i32).init(alloc, 2);
    defer cache.deinit();

    try std.testing.expect(!cache.has("a"));
    try std.testing.expect(cache.get("a") == null);

    try cache.set("a", 1);
    try cache.set("b", 2);
    try std.testing.expect(cache.has("a"));
    try std.testing.expectEqual(@as(i32, 1), cache.get("a").?);
    try std.testing.expectEqual(@as(i32, 2), cache.get("b").?);

    // Trigger rotation: prev={a,b}, curr={c}
    try cache.set("c", 3);
    try std.testing.expect(cache.has("a"));
    try std.testing.expect(cache.has("c"));

    // Promote "a" from prev to curr
    try std.testing.expectEqual(@as(i32, 1), cache.get("a").?);

    // Another rotation evicts old prev ("b")
    try cache.set("d", 4);
    try std.testing.expect(!cache.has("b"));
    try std.testing.expectEqual(@as(i32, 1), cache.get("a").?);
    try std.testing.expectEqual(@as(i32, 4), cache.get("d").?);

    // Overwrite existing key in curr
    try cache.set("d", 40);
    try std.testing.expectEqual(@as(i32, 40), cache.get("d").?);

    cache.clear();
    try std.testing.expect(!cache.has("a"));
    try std.testing.expect(!cache.has("d"));
    std.debug.print("PASS testPkgFlru\n", .{});
}
