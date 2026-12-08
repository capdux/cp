import * as impl_serde from "../../packages/impl-serde/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. toHex & fromHex
    const raw_bytes: [4]u8 = .{ @as(u8, 0x00), @as(u8, 0x0a), @as(u8, 0xbc), @as(u8, 0x10) };
    const compact = try impl_serde.toHex(alloc, &raw_bytes, true);
    defer alloc.free(compact);
    if (!std.mem.eql(u8, compact, "0xabc10")) return error.CompactHexMismatch;

    const full = try impl_serde.toHex(alloc, &raw_bytes, false);
    defer alloc.free(full);
    if (!std.mem.eql(u8, full, "0x000abc10")) return error.FullHexMismatch;

    const zero_bytes: [4]u8 = .{ @as(u8, 0), @as(u8, 0), @as(u8, 0), @as(u8, 0) };
    const zero_hex = try impl_serde.toHex(alloc, &zero_bytes, true);
    defer alloc.free(zero_hex);
    if (!std.mem.eql(u8, zero_hex, "0x0")) return error.ZeroHexMismatch;

    const dec_buf = try impl_serde.fromHex(alloc, "0x0abc10");
    defer alloc.free(dec_buf);
    if (dec_buf.len != 3 or dec_buf[0] != 0x0a or dec_buf[1] != 0xbc or dec_buf[2] != 0x10) return error.FromHexMismatch;

    // 2. UintSerde(4) = U256
    const U256 = impl_serde.UintSerde(4);
    const w: [4]u64 = .{ @as(u64, 0x1234), @as(u64, 0), @as(u64, 0), @as(u64, 0) };
    const u_hex = try U256.serializeHex(alloc, w);
    defer alloc.free(u_hex);
    if (!std.mem.eql(u8, u_hex, "0x1234")) return error.UintHexMismatch;
    const w2 = try U256.deserializeHex(u_hex);
    if (w2[0] != 0x1234 or w2[1] != 0) return error.UintDeserializeMismatch;

    // 3. FixedHashSerde(4)
    const H32 = impl_serde.FixedHashSerde(4);
    const h: [4]u8 = .{ @as(u8, 0xde), @as(u8, 0xad), @as(u8, 0xbe), @as(u8, 0xef) };
    const h_hex = try H32.serializeHex(alloc, h);
    defer alloc.free(h_hex);
    if (!std.mem.eql(u8, h_hex, "0xdeadbeef")) return error.HashHexMismatch;
    const h2 = try H32.deserializeHex(h_hex);
    if (!std.mem.eql(u8, &h, &h2)) return error.HashDeserializeMismatch;

    // 4. u64 helpers & validation
    const n_hex = try impl_serde.u64ToHex(alloc, 255);
    defer alloc.free(n_hex);
    if (!std.mem.eql(u8, n_hex, "0xff")) return error.U64HexMismatch;
    if ((try impl_serde.hexToU64(n_hex)) != 255) return error.HexToU64Mismatch;
    if (!impl_serde.isValidHex("0xdeadBEEF", true) or impl_serde.isValidHex("0xGG", true)) return error.ValidHexCheckFailed;

    print("testPkgImplSerde: ALL PASSED\n");
}
