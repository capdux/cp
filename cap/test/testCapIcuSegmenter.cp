// End-to-end native cdylib test for @cap/icu-segmenter (crates.io/icu_segmenter@2.4.0)
const std = @import("std");
import { graphemeBreaks, lineBreaks, sentenceBreaks, version, wordBreaks } from "@cap/icu-segmenter";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(std.mem.startsWith(u8, version(), "icu_segmenter"));

    const gb = try graphemeBreaks(allocator, "hello");
    defer allocator.free(gb);
    try std.testing.expectEqual(@as(usize, 6), gb.len);

    const wb = try wordBreaks(allocator, "hello world");
    defer allocator.free(wb);
    try std.testing.expect(wb.len >= 4);

    const sb = try sentenceBreaks(allocator, "Hello world. How are you?");
    defer allocator.free(sb);
    try std.testing.expect(sb.len >= 3);

    const lb = try lineBreaks(allocator, "hello world");
    defer allocator.free(lb);
    try std.testing.expect(lb.len >= 3);

    std.debug.print("testCapIcuSegmenter: PASS\n", .{});
}
