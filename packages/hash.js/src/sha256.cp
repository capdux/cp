// SHA-256 and SHA-224 streaming hashes wrapping `cap:crypto` StreamingHasher.

const std = @import("std");
import { StreamingHasher, HashAlg } from "cap:crypto";
import { Endian, toArray, toHex, encodeDigest } from "./utils.cp";
import { BlockHashMeta } from "./common.cp";

pub const SHA256_BLOCK_SIZE: usize = 512;
pub const SHA256_OUT_SIZE: usize = 256;
pub const SHA256_HMAC_STRENGTH: usize = 192;
pub const SHA256_PAD_LENGTH: usize = 64;
pub const SHA256_DIGEST_BYTES: usize = 32;

pub const SHA224_BLOCK_SIZE: usize = 512;
pub const SHA224_OUT_SIZE: usize = 224;
pub const SHA224_HMAC_STRENGTH: usize = 192;
pub const SHA224_PAD_LENGTH: usize = 64;
pub const SHA224_DIGEST_BYTES: usize = 28;

pub const SHA256 = struct {
    pub hasher: StreamingHasher,
    pub total_bytes: u64 = 0,

    pub static fn init(): SHA256 {
        return SHA256 {
            hasher: StreamingHasher.init(HashAlg.Sha256),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: SHA256_BLOCK_SIZE,
            out_size_bits: SHA256_OUT_SIZE,
            hmac_strength: SHA256_HMAC_STRENGTH,
            pad_length_bits: SHA256_PAD_LENGTH,
            endian: Endian.big,
        };
    }

    pub static fn blockSize(): usize {
        return SHA256_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return SHA256_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return SHA256_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return SHA256_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *SHA256 {
        _.hasher.update(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*SHA256 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.update(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        return _.hasher.final(out_buf);
    }

    pub fn digestBytes(*_): [SHA256_DIGEST_BYTES]u8 {
        let out: [SHA256_DIGEST_BYTES]u8 = [0; SHA256_DIGEST_BYTES];
        * = _.hasher.final(out[0..SHA256_DIGEST_BYTES]) catch unreachable;
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..SHA256_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..SHA256_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = StreamingHasher.init(HashAlg.Sha256);
        _.total_bytes = 0;
    }
};

pub const SHA224 = struct {
    pub hasher: StreamingHasher,
    pub total_bytes: u64 = 0,

    pub static fn init(): SHA224 {
        return SHA224 {
            hasher: StreamingHasher.init(HashAlg.Sha224),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: SHA224_BLOCK_SIZE,
            out_size_bits: SHA224_OUT_SIZE,
            hmac_strength: SHA224_HMAC_STRENGTH,
            pad_length_bits: SHA224_PAD_LENGTH,
            endian: Endian.big,
        };
    }

    pub static fn blockSize(): usize {
        return SHA224_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return SHA224_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return SHA224_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return SHA224_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *SHA224 {
        _.hasher.update(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*SHA224 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.update(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        return _.hasher.final(out_buf);
    }

    pub fn digestBytes(*_): [SHA224_DIGEST_BYTES]u8 {
        let out: [SHA224_DIGEST_BYTES]u8 = [0; SHA224_DIGEST_BYTES];
        * = _.hasher.final(out[0..SHA224_DIGEST_BYTES]) catch unreachable;
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..SHA224_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..SHA224_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = StreamingHasher.init(HashAlg.Sha224);
        _.total_bytes = 0;
    }
};

pub fn sha256(): SHA256 {
    return SHA256.init();
}

pub fn sha224(): SHA224 {
    return SHA224.init();
}

pub fn sha256Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = SHA256.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn sha224Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = SHA224.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn sha256Bytes(data: []const u8): [SHA256_DIGEST_BYTES]u8 {
    let h = SHA256.init();
    * = h.update(data);
    return h.digestBytes();
}

pub fn sha224Bytes(data: []const u8): [SHA224_DIGEST_BYTES]u8 {
    let h = SHA224.init();
    * = h.update(data);
    return h.digestBytes();
}
