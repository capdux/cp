import * as impl_codec from "../../packages/impl-codec/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const U256Codec = impl_codec.UintCodec(4);
    if (U256Codec.maxEncodedLen() != 32) return error.UintMaxLenMismatch;

    const words: [4]u64 = .{ @as(u64, 0x0102030405060708), @as(u64, 0x1122334455667788), @as(u64, 0xdeadbeefcafebabe), @as(u64, 42) };
    let buf: [32]u8 = undefined;
    U256Codec.encode(words, &buf);
    const decoded = try U256Codec.decode(&buf);
    if (decoded[0] != words[0] or decoded[2] != words[2] or decoded[3] != 42) return error.UintRoundTripFailed;

    const H160Codec = impl_codec.FixedHashCodec(20);
    if (H160Codec.maxEncodedLen() != 20) return error.HashMaxLenMismatch;
    let hash_in: [20]u8 = undefined;
    let i: usize = 0;
    while (i < 20) {
        hash_in[i] = @intCast(i + 1);
        i += 1;
    }
    let hash_buf: [20]u8 = undefined;
    H160Codec.encode(hash_in, &hash_buf);
    const hash_out = try H160Codec.decode(&hash_buf);
    if (!std.mem.eql(u8, &hash_in, &hash_out)) return error.HashRoundTripFailed;

    print("testPkgImplCodec: ALL PASSED\n");
}
