import {
    getRandomValues,
    randomUUID,
    subtleDigest,
    subtleSignHmac,
    subtleVerifyHmac,
} from "../../packages/uncrypto/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // getRandomValues
    let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const filled = getRandomValues(&buf);
    try std.testing.expectEqual(@as(usize, 16), filled.len);

    // randomUUID v4 format
    const uuid = randomUUID();
    try std.testing.expectEqual(@as(usize, 36), uuid.len);
    try std.testing.expectEqual(@as(u8, '-'), uuid[8]);
    try std.testing.expectEqual(@as(u8, '4'), uuid[14]);

    // subtle.digest SHA-256("abc")
    const d256 = try subtleDigest(alloc, "SHA-256", "abc");
    defer alloc.free(d256);
    try std.testing.expectEqual(@as(usize, 32), d256.len);
    try std.testing.expectEqual(@as(u8, 0xba), d256[0]);
    try std.testing.expectEqual(@as(u8, 0x78), d256[1]);

    const d1 = try subtleDigest(alloc, "SHA-1", "abc");
    defer alloc.free(d1);
    try std.testing.expectEqual(@as(usize, 20), d1.len);

    const d512 = try subtleDigest(alloc, "SHA-512", "abc");
    defer alloc.free(d512);
    try std.testing.expectEqual(@as(usize, 64), d512.len);

    // subtle HMAC sign & verify
    const mac = try subtleSignHmac(alloc, "SHA-256", "secret", "payload");
    defer alloc.free(mac);
    try std.testing.expect(try subtleVerifyHmac(alloc, "SHA-256", "secret", mac, "payload"));
    try std.testing.expect(!(try subtleVerifyHmac(alloc, "SHA-256", "wrong", mac, "payload")));
    try std.testing.expectError(error.UnsupportedAlgorithm, subtleDigest(alloc, "MD4", "abc"));
}
