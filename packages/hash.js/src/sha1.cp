// SHA-1 streaming hash wrapping `cap:crypto` StreamingHasher.

const std = @import("std");
import { StreamingHasher, HashAlg } from "cap:crypto";
import { Endian, toArray, toHex, encodeDigest } from "./utils.cp";
import { BlockHashMeta } from "./common.cp";

pub const SHA1_BLOCK_SIZE: usize = 512;
pub const SHA1_OUT_SIZE: usize = 160;
pub const SHA1_HMAC_STRENGTH: usize = 80;
pub const SHA1_PAD_LENGTH: usize = 64;
pub const SHA1_DIGEST_BYTES: usize = 20;

pub const SHA1 = struct {
    pub hasher: StreamingHasher,
    pub total_bytes: u64 = 0,

    pub static fn init(): SHA1 {
        return SHA1 {
            hasher: StreamingHasher.init(HashAlg.Sha1),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: SHA1_BLOCK_SIZE,
            out_size_bits: SHA1_OUT_SIZE,
            hmac_strength: SHA1_HMAC_STRENGTH,
            pad_length_bits: SHA1_PAD_LENGTH,
            endian: Endian.big,
        };
    }

    pub static fn blockSize(): usize {
        return SHA1_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return SHA1_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return SHA1_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return SHA1_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *SHA1 {
        _.hasher.update(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*SHA1 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.update(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        return _.hasher.final(out_buf);
    }

    pub fn digestBytes(*_): [SHA1_DIGEST_BYTES]u8 {
        let out: [SHA1_DIGEST_BYTES]u8 = [0; SHA1_DIGEST_BYTES];
        * = _.hasher.final(out[0..SHA1_DIGEST_BYTES]) catch unreachable;
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..SHA1_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..SHA1_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = StreamingHasher.init(HashAlg.Sha1);
        _.total_bytes = 0;
    }
};

pub fn sha1(): SHA1 {
    return SHA1.init();
}

pub fn sha1Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = SHA1.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn sha1Bytes(data: []const u8): [SHA1_DIGEST_BYTES]u8 {
    let h = SHA1.init();
    * = h.update(data);
    return h.digestBytes();
}
