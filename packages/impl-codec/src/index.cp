// Source: crates.io/impl-codec@0.7.1 (https://github.com/paritytech/parity-common, MIT OR Apache-2.0) | Upstream LOC: 71 -> CP LOC: 71 (100.0%)
// Parity SCALE codec serialization support for fixed-size unsigned integers and fixed hashes.

const std = @import("std");
import * as codec from "../../parity-scale-codec/src/index.cp";

export { codec };

pub const CodecError = error{
    UnexpectedEof,
    BufferTooSmall,
    OutOfMemory,
};

/// Generate SCALE encode/decode helpers for a little-endian `N`-limb (`N * 8` bytes) unsigned integer.
pub fn UintCodec(comptime limbs: usize): type {
    return struct {
        pub const BYTE_LEN: usize = limbs * 8;
        pub const Words = [limbs]u64;

        pub static fn maxEncodedLen(): usize {
            return BYTE_LEN;
        }

        pub static fn encode(words: Words, out: *[BYTE_LEN]u8) {
            let i: usize = 0;
            while (i < limbs) {
                std.mem.writeInt(u64, out[i * 8 ..][0..8], words[i], .little);
                i += 1;
            }
        }

        pub static fn decode(input: []const u8): !Words {
            if (input.len < BYTE_LEN) return CodecError.UnexpectedEof;
            let words: Words = undefined;
            let i: usize = 0;
            while (i < limbs) {
                words[i] = std.mem.readInt(u64, input[i * 8 ..][0..8], .little);
                i += 1;
            }
            return words;
        }
    };
}

/// Generate SCALE encode/decode helpers for a fixed-size `len`-byte hash type.
pub fn FixedHashCodec(comptime len: usize): type {
    return struct {
        pub const BYTE_LEN: usize = len;
        pub const Bytes = [len]u8;

        pub static fn maxEncodedLen(): usize {
            return BYTE_LEN;
        }

        pub static fn encode(hash: Bytes, out: *[BYTE_LEN]u8) {
            @memcpy(out, &hash);
        }

        pub static fn decode(input: []const u8): !Bytes {
            if (input.len < BYTE_LEN) return CodecError.UnexpectedEof;
            let bytes: Bytes = undefined;
            @memcpy(&bytes, input[0..BYTE_LEN]);
            return bytes;
        }

        pub static fn encodeAlloc(allocator: std.mem.Allocator, hash: Bytes): ![]u8 {
            return unsafe { allocator.dupe(u8, &hash) };
        }
    };
}
