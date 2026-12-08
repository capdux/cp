// Source: crates.io/libsecp256k1-gen-ecmult@0.3.0 (https://github.com/paritytech/libsecp256k1, Apache-2.0) | Upstream LOC: 24 -> CP LOC: 25 (104.2%)
// Formatter for precomputed secp256k1 ECMult affine storage tables.
const std = @import("std");
pub struct FieldStorage { pub limbs: [8]u32 }

pub struct AffineStorage {
    pub x: FieldStorage,
    pub y: FieldStorage,
}

pub fn generateTo(allocator: std.mem.Allocator, entries: []const AffineStorage): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '[');
    let i: usize = 0;
    while (i < entries.len) {
        const pg = entries[i];
        const line = try std.fmt.allocPrint(allocator, "    AffineStorage.init(FieldStorage.init({d},{d},{d},{d},{d},{d},{d},{d}), FieldStorage.init({d},{d},{d},{d},{d},{d},{d},{d})),\n", .{ pg.x.limbs[7], pg.x.limbs[6], pg.x.limbs[5], pg.x.limbs[4], pg.x.limbs[3], pg.x.limbs[2], pg.x.limbs[1], pg.x.limbs[0], pg.y.limbs[7], pg.y.limbs[6], pg.y.limbs[5], pg.y.limbs[4], pg.y.limbs[3], pg.y.limbs[2], pg.y.limbs[1], pg.y.limbs[0] });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }
    try out.append(allocator, ']');
    return out.toOwnedSlice(allocator);
}
