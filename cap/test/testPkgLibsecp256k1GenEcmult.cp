import * as gen_ecmult from "../../packages/libsecp256k1-gen-ecmult/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    const limbs_x: [8]u32 = .{ @as(u32, 1), @as(u32, 2), @as(u32, 3), @as(u32, 4), @as(u32, 5), @as(u32, 6), @as(u32, 7), @as(u32, 8) };
    const limbs_y: [8]u32 = .{ @as(u32, 9), @as(u32, 10), @as(u32, 11), @as(u32, 12), @as(u32, 13), @as(u32, 14), @as(u32, 15), @as(u32, 16) };
    const items: [1]gen_ecmult.AffineStorage = .{ gen_ecmult.AffineStorage{
        .x = gen_ecmult.FieldStorage{ .limbs = limbs_x },
        .y = gen_ecmult.FieldStorage{ .limbs = limbs_y },
    } };
    const rendered = try gen_ecmult.generateTo(alloc, &items);
    defer alloc.free(rendered);
    if (rendered[0] != '[' or rendered[rendered.len - 1] != ']') return error.FormatMismatch;
    if (std.mem.indexOf(u8, rendered, "8,7,6,5,4,3,2,1") == null) return error.LimbOrderMismatch;
    print("testPkgLibsecp256k1GenEcmult: ALL PASSED\n");
}
