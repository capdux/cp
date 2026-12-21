// RIPEMD-160 streaming hash wrapping `packages/ripemd`.

const std = @import("std");
import { Ripemd160, RIPEMD160_DIGEST_LEN } from "ripemd";
import { Endian, toArray, toHex, encodeDigest } from "./utils.cp";
import { BlockHashMeta } from "./common.cp";

pub const RIPEMD160_BLOCK_SIZE: usize = 512;
pub const RIPEMD160_OUT_SIZE: usize = 160;
pub const RIPEMD160_HMAC_STRENGTH: usize = 192;
pub const RIPEMD160_PAD_LENGTH: usize = 64;
pub const RIPEMD160_DIGEST_BYTES: usize = RIPEMD160_DIGEST_LEN;

pub const RIPEMD160 = struct {
    pub hasher: Ripemd160,
    pub total_bytes: u64 = 0,

    pub static fn init(): RIPEMD160 {
        return RIPEMD160 {
            hasher: Ripemd160.new(),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: RIPEMD160_BLOCK_SIZE,
            out_size_bits: RIPEMD160_OUT_SIZE,
            hmac_strength: RIPEMD160_HMAC_STRENGTH,
            pad_length_bits: RIPEMD160_PAD_LENGTH,
            endian: Endian.little,
        };
    }

    pub static fn blockSize(): usize {
        return RIPEMD160_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return RIPEMD160_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return RIPEMD160_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return RIPEMD160_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *RIPEMD160 {
        _.hasher.updateSlice(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*RIPEMD160 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.updateSlice(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        if (out_buf.len < RIPEMD160_DIGEST_BYTES) {
            return error.BufferTooSmall;
        }
        _.hasher.finalize(out_buf[0..RIPEMD160_DIGEST_BYTES]);
        return out_buf[0..RIPEMD160_DIGEST_BYTES];
    }

    pub fn digestBytes(*_): [RIPEMD160_DIGEST_BYTES]u8 {
        let out: [RIPEMD160_DIGEST_BYTES]u8 = [0; RIPEMD160_DIGEST_BYTES];
        _.hasher.finalize(out[0..RIPEMD160_DIGEST_BYTES]);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..RIPEMD160_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..RIPEMD160_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = Ripemd160.new();
        _.total_bytes = 0;
    }
};

pub fn ripemd160(): RIPEMD160 {
    return RIPEMD160.init();
}

pub fn ripemd160Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = RIPEMD160.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn ripemd160Bytes(data: []const u8): [RIPEMD160_DIGEST_BYTES]u8 {
    let h = RIPEMD160.init();
    * = h.update(data);
    return h.digestBytes();
}
