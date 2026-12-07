import { getCacheKey } from "../../packages/metro-cache-key/src/index.cp";
import { writeFileSync, remove } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const f1 = "/tmp/test_metro_ck_1.txt";
    const f2 = "/tmp/test_metro_ck_2.txt";
    writeFileSync(f1, "alpha");
    writeFileSync(f2, "beta");
    defer { remove(f1); remove(f2); }

    const files: [2][]const u8 = [f1, f2];
    const k1 = try getCacheKey(alloc, &files);
    defer alloc.free(k1);
    const k2 = try getCacheKey(alloc, &files);
    defer alloc.free(k2);
    try std.testing.expectEqual(@as(usize, 32), k1.len);
    try std.testing.expectEqualStrings(k1, k2);

    // Order matters
    const rev: [2][]const u8 = [f2, f1];
    const k3 = try getCacheKey(alloc, &rev);
    defer alloc.free(k3);
    try std.testing.expect(!std.mem.eql(u8, k1, k3));
}
