// SHA-512 and SHA-384 streaming hashes wrapping `cap:crypto` StreamingHasher.

const std = @import("std");
import { StreamingHasher, HashAlg } from "cap:crypto";
import { Endian, toArray, toHex, encodeDigest } from "./utils.cp";
import { BlockHashMeta } from "./common.cp";

pub const SHA512_BLOCK_SIZE: usize = 1024;
pub const SHA512_OUT_SIZE: usize = 512;
pub const SHA512_HMAC_STRENGTH: usize = 192;
pub const SHA512_PAD_LENGTH: usize = 128;
pub const SHA512_DIGEST_BYTES: usize = 64;

pub const SHA384_BLOCK_SIZE: usize = 1024;
pub const SHA384_OUT_SIZE: usize = 384;
pub const SHA384_HMAC_STRENGTH: usize = 192;
pub const SHA384_PAD_LENGTH: usize = 128;
pub const SHA384_DIGEST_BYTES: usize = 48;

pub const SHA512 = struct {
    pub hasher: StreamingHasher,
    pub total_bytes: u64 = 0,

    pub static fn init(): SHA512 {
        return SHA512 {
            hasher: StreamingHasher.init(HashAlg.Sha512),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: SHA512_BLOCK_SIZE,
            out_size_bits: SHA512_OUT_SIZE,
            hmac_strength: SHA512_HMAC_STRENGTH,
            pad_length_bits: SHA512_PAD_LENGTH,
            endian: Endian.big,
        };
    }

    pub static fn blockSize(): usize {
        return SHA512_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return SHA512_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return SHA512_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return SHA512_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *SHA512 {
        _.hasher.update(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*SHA512 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.update(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        return _.hasher.final(out_buf);
    }

    pub fn digestBytes(*_): [SHA512_DIGEST_BYTES]u8 {
        let out: [SHA512_DIGEST_BYTES]u8 = [0; SHA512_DIGEST_BYTES];
        * = _.hasher.final(out[0..SHA512_DIGEST_BYTES]) catch unreachable;
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..SHA512_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..SHA512_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = StreamingHasher.init(HashAlg.Sha512);
        _.total_bytes = 0;
    }
};

pub const SHA384 = struct {
    pub hasher: StreamingHasher,
    pub total_bytes: u64 = 0,

    pub static fn init(): SHA384 {
        return SHA384 {
            hasher: StreamingHasher.init(HashAlg.Sha384),
            total_bytes: 0,
        };
    }

    pub static fn meta(): BlockHashMeta {
        return BlockHashMeta {
            block_size_bits: SHA384_BLOCK_SIZE,
            out_size_bits: SHA384_OUT_SIZE,
            hmac_strength: SHA384_HMAC_STRENGTH,
            pad_length_bits: SHA384_PAD_LENGTH,
            endian: Endian.big,
        };
    }

    pub static fn blockSize(): usize {
        return SHA384_BLOCK_SIZE;
    }

    pub static fn outSize(): usize {
        return SHA384_OUT_SIZE;
    }

    pub static fn hmacStrength(): usize {
        return SHA384_HMAC_STRENGTH;
    }

    pub static fn padLength(): usize {
        return SHA384_PAD_LENGTH;
    }

    pub fn update(*_, data: []const u8): *SHA384 {
        _.hasher.update(data);
        _.total_bytes += @as(u64, data.len);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*SHA384 {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.hasher.update(bytes);
        _.total_bytes += @as(u64, bytes.len);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        return _.hasher.final(out_buf);
    }

    pub fn digestBytes(*_): [SHA384_DIGEST_BYTES]u8 {
        let out: [SHA384_DIGEST_BYTES]u8 = [0; SHA384_DIGEST_BYTES];
        * = _.hasher.final(out[0..SHA384_DIGEST_BYTES]) catch unreachable;
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        const raw = _.digestBytes();
        return encodeDigest(alloc, raw[0..SHA384_DIGEST_BYTES], enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        const raw = _.digestBytes();
        return toHex(alloc, raw[0..SHA384_DIGEST_BYTES]);
    }

    pub fn reset(*_) {
        _.hasher = StreamingHasher.init(HashAlg.Sha384);
        _.total_bytes = 0;
    }
};

pub fn sha512(): SHA512 {
    return SHA512.init();
}

pub fn sha384(): SHA384 {
    return SHA384.init();
}

pub fn sha512Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = SHA512.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn sha384Hex(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let h = SHA384.init();
    * = h.update(data);
    return h.digestHex(alloc);
}

pub fn sha512Bytes(data: []const u8): [SHA512_DIGEST_BYTES]u8 {
    let h = SHA512.init();
    * = h.update(data);
    return h.digestBytes();
}

pub fn sha384Bytes(data: []const u8): [SHA384_DIGEST_BYTES]u8 {
    let h = SHA384.init();
    * = h.update(data);
    return h.digestBytes();
}
