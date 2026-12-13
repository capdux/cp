// Unit tests for packages/msgpackr-extract (npm/msgpackr-extract@3.0.7)
const std = @import("std");
import { ExtractError, extractStrings, isAllAscii, isNativeAvailable, isValidUtf8, packStrings } from "../../packages/msgpackr-extract/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    try std.testing.expect(isNativeAvailable());
    try std.testing.expect(isAllAscii("hello world 1234567890"));
    try std.testing.expect(!isAllAscii("caf\xC3\xA9"));
    try std.testing.expect(isValidUtf8("caf\xC3\xA9 \xE2\x9C\x93"));

    let inputs: [3][]const u8 = std.mem.zeroes([3][]const u8);
    inputs[0] = "hello";
    inputs[1] = "caf\xC3\xA9";
    inputs[2] = "this is a longer string over thirty one bytes for str8 encoding!";

    const encoded = try packStrings(allocator, &inputs);
    defer allocator.free(encoded);

    let extracted = try extractStrings(allocator, 0, encoded.len, encoded);
    defer extracted.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), extracted.len());
    try std.testing.expectEqualStrings("hello", extracted.get(0).?);
    try std.testing.expectEqualStrings("caf\xC3\xA9", extracted.get(1).?);
    try std.testing.expectEqual(@as(usize, 2), extracted.ascii_count);
    try std.testing.expectEqual(@as(usize, 1), extracted.utf8_count);

    let bad: [2]u8 = std.mem.zeroes([2]u8);
    bad[0] = 0xC0;
    bad[1] = 0x00;
    try std.testing.expectError(ExtractError.InvalidToken, extractStrings(allocator, 0, bad.len, &bad));

    std.debug.print("testPkgMsgpackrExtract: PASS\n", .{});
}
