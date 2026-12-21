// Source: npm/unique-slug@7.0.0 (https://github.com/npm/unique-slug, ISC) | Upstream LOC: 11 -> CP LOC: 13 (118.2%)
const std = @import("std");
import { murmur3_32, fillRandom } from "cap:crypto";
pub fn uniqueSlugBuf(uniq: ([]const u8)?): [8]u8 {
    let raw: [4]u8 = [0; 4];
    if (uniq != null && uniq.?.len > 0) std.mem.writeInt(u32, &raw, murmur3_32(uniq.?, 0), .big)
    else fillRandom(&raw);
    return std.fmt.bytesToHex(raw, .lower);
}
pub fn uniqueSlug(allocator: std.mem.Allocator, uniq: ([]const u8)?): ![]u8 {
    const buf = uniqueSlugBuf(uniq);
    return unsafe { allocator.dupe(u8, &buf) };
}
