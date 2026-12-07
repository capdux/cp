import { hexLen, hexLenOne, decodeInto, decodeOneInto } from "../../packages/hex-literal/src/index.cp";
const std = @import("std");

fn main(): !void {
    const s = "01:23 45\t67\n89 ab CD ef";
    const n = try hexLenOne(s);
    try std.testing.expectEqual(@as(usize, 8), n);

    let buf: [8]u8 = undefined;
    const written = try decodeOneInto(s, &buf);
    try std.testing.expectEqual(@as(usize, 8), written);
    const expected: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef];
    try std.testing.expectEqualSlices(u8, &expected, &buf);

    const parts: [3][]const u8 = ["de ad", "be ef", "00 ff"];
    const n2 = try hexLen(&parts);
    try std.testing.expectEqual(@as(usize, 6), n2);

    let buf2: [6]u8 = undefined;
    const written2 = try decodeInto(&parts, &buf2);
    try std.testing.expectEqual(@as(usize, 6), written2);
    const expected2: [6]u8 = [0xde, 0xad, 0xbe, 0xef, 0x00, 0xff];
    try std.testing.expectEqualSlices(u8, &expected2, &buf2);

    try std.testing.expectError(error.OddNumberOfDigits, hexLenOne("abc"));
    try std.testing.expectError(error.InvalidAsciiChar, hexLenOne("0g"));
    try std.testing.expectError(error.NonAsciiChar, hexLenOne("\xff\x00"));

    let small: [1]u8 = undefined;
    try std.testing.expectError(error.BufferTooSmall, decodeOneInto("0102", &small));
}
