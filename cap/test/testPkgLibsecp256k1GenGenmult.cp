import * as gen_genmult from "../../packages/libsecp256k1-gen-genmult/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;
    const limbs: [8]u32 = .{ @as(u32, 1), @as(u32, 0), @as(u32, 0), @as(u32, 0), @as(u32, 0), @as(u32, 0), @as(u32, 0), @as(u32, 9) };
    const row0: [1]gen_genmult.AffineStorage = .{ gen_genmult.AffineStorage{
        .x = gen_genmult.FieldStorage{ .limbs = limbs },
        .y = gen_genmult.FieldStorage{ .limbs = limbs },
    } };
    const rows: [1][]const gen_genmult.AffineStorage = .{ &row0 };
    const rendered = try gen_genmult.generateTo(alloc, &rows);
    defer alloc.free(rendered);
    if (rendered[0] != '[' or rendered[rendered.len - 1] != ']') return error.FormatMismatch;
    if (std.mem.indexOf(u8, rendered, "9,0,0,0,0,0,0,1") == null) return error.LimbOrderMismatch;
    print("testPkgLibsecp256k1GenGenmult: ALL PASSED\n");
}
