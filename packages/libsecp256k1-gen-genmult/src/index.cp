// Source: crates.io/libsecp256k1-gen-genmult@0.3.0 (https://github.com/paritytech/libsecp256k1, Apache-2.0) | Upstream LOC: 29 -> CP LOC: 30 (103.4%)
// Formatter for precomputed secp256k1 ECMultGen 2D (64x16) affine storage tables.

const std = @import("std");
import * as ecmult from "../../libsecp256k1-gen-ecmult/src/index.cp";

pub const FieldStorage = ecmult.FieldStorage;
pub const AffineStorage = ecmult.AffineStorage;

pub fn generateTo(allocator: std.mem.Allocator, rows: []const []const AffineStorage): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '[');
    let j: usize = 0;
    while (j < rows.len) {
        try out.appendSlice(allocator, "    [\n");
        let i: usize = 0;
        while (i < rows[j].len) {
            const pg = rows[j][i];
            const line = try std.fmt.allocPrint(allocator, "        AffineStorage.init(FieldStorage.init({d},{d},{d},{d},{d},{d},{d},{d}), FieldStorage.init({d},{d},{d},{d},{d},{d},{d},{d})),\n", .{ pg.x.limbs[7], pg.x.limbs[6], pg.x.limbs[5], pg.x.limbs[4], pg.x.limbs[3], pg.x.limbs[2], pg.x.limbs[1], pg.x.limbs[0], pg.y.limbs[7], pg.y.limbs[6], pg.y.limbs[5], pg.y.limbs[4], pg.y.limbs[3], pg.y.limbs[2], pg.y.limbs[1], pg.y.limbs[0] });
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
            i += 1;
        }
        try out.appendSlice(allocator, "    ],\n");
        j += 1;
    }
    try out.append(allocator, ']');
    return out.toOwnedSlice(allocator);
}
