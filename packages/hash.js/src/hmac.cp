// RFC 2104 streaming HMAC supporting SHA-1, SHA-224, SHA-256, SHA-384, SHA-512, and RIPEMD-160.

const std = @import("std");
import { toArray, toHex, encodeDigest } from "./utils.cp";
import { SHA1, SHA1_DIGEST_BYTES } from "./sha1.cp";
import { SHA256, SHA224, SHA256_DIGEST_BYTES, SHA224_DIGEST_BYTES } from "./sha256.cp";
import { SHA512, SHA384, SHA512_DIGEST_BYTES, SHA384_DIGEST_BYTES } from "./sha512.cp";
import { RIPEMD160, RIPEMD160_DIGEST_BYTES } from "./ripemd.cp";

pub const HmacAlg = enum {
    sha1,
    sha224,
    sha256,
    sha384,
    sha512,
    ripemd160,

    pub fn blockBytes(): usize {
        return switch (_) {
            .sha1 => 64,
            .sha224 => 64,
            .sha256 => 64,
            .sha384 => 128,
            .sha512 => 128,
            .ripemd160 => 64,
        };
    }

    pub fn outBytes(): usize {
        return switch (_) {
            .sha1 => SHA1_DIGEST_BYTES,
            .sha224 => SHA224_DIGEST_BYTES,
            .sha256 => SHA256_DIGEST_BYTES,
            .sha384 => SHA384_DIGEST_BYTES,
            .sha512 => SHA512_DIGEST_BYTES,
            .ripemd160 => RIPEMD160_DIGEST_BYTES,
        };
    }
};

const AnyHasher = union(enum) {
    sha1: SHA1,
    sha224: SHA224,
    sha256: SHA256,
    sha384: SHA384,
    sha512: SHA512,
    ripemd160: RIPEMD160,

    fn init(alg: HmacAlg): AnyHasher {
        return switch (alg) {
            .sha1 => AnyHasher { .sha1 = SHA1.init() },
            .sha224 => AnyHasher { .sha224 = SHA224.init() },
            .sha256 => AnyHasher { .sha256 = SHA256.init() },
            .sha384 => AnyHasher { .sha384 = SHA384.init() },
            .sha512 => AnyHasher { .sha512 = SHA512.init() },
            .ripemd160 => AnyHasher { .ripemd160 = RIPEMD160.init() },
        };
    }

    fn update(*_, data: []const u8) {
        switch (_.*) {
            .sha1 => |*h| { * = h.update(data); },
            .sha224 => |*h| { * = h.update(data); },
            .sha256 => |*h| { * = h.update(data); },
            .sha384 => |*h| { * = h.update(data); },
            .sha512 => |*h| { * = h.update(data); },
            .ripemd160 => |*h| { * = h.update(data); },
        }
    }

    fn finalize(*_, out_buf: []u8): usize {
        switch (_.*) {
            .sha1 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..SHA1_DIGEST_BYTES], d[0..SHA1_DIGEST_BYTES]);
                return SHA1_DIGEST_BYTES;
            },
            .sha224 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..SHA224_DIGEST_BYTES], d[0..SHA224_DIGEST_BYTES]);
                return SHA224_DIGEST_BYTES;
            },
            .sha256 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..SHA256_DIGEST_BYTES], d[0..SHA256_DIGEST_BYTES]);
                return SHA256_DIGEST_BYTES;
            },
            .sha384 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..SHA384_DIGEST_BYTES], d[0..SHA384_DIGEST_BYTES]);
                return SHA384_DIGEST_BYTES;
            },
            .sha512 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..SHA512_DIGEST_BYTES], d[0..SHA512_DIGEST_BYTES]);
                return SHA512_DIGEST_BYTES;
            },
            .ripemd160 => |*h| {
                const d = h.digestBytes();
                @memcpy(out_buf[0..RIPEMD160_DIGEST_BYTES], d[0..RIPEMD160_DIGEST_BYTES]);
                return RIPEMD160_DIGEST_BYTES;
            },
        }
    }
};

pub const Hmac = struct {
    pub alg: HmacAlg,
    pub block_size: usize,
    pub out_size: usize,
    pub inner: AnyHasher,
    pub outer: AnyHasher,

    pub static fn init(alg: HmacAlg, key: []const u8): Hmac {
        const blk = alg.blockBytes();
        const out_sz = alg.outBytes();
        let key_block: [128]u8 = [0; 128];

        if (key.len > blk) {
            let kh = AnyHasher.init(alg);
            kh.update(key);
            const klen = kh.finalize(key_block[0..out_sz]);
            let i: usize = klen;
            while (i < blk) {
                key_block[i] = 0;
                i += 1;
            }
        } else {
            @memcpy(key_block[0..key.len], key);
        }

        for (i of 0..blk) {
            key_block[i] ^= 0x36;
        }
        let inner = AnyHasher.init(alg);
        inner.update(key_block[0..blk]);

        // 0x36 ^ 0x5c = 0x6a
        for (i of 0..blk) {
            key_block[i] ^= 0x6a;
        }
        let outer = AnyHasher.init(alg);
        outer.update(key_block[0..blk]);

        return Hmac {
            alg: alg,
            block_size: blk,
            out_size: out_sz,
            inner: inner,
            outer: outer,
        };
    }

    pub static fn initEncoded(alloc: std.mem.Allocator, alg: HmacAlg, key: []const u8, enc: ([]const u8)?): !Hmac {
        const key_bytes = try toArray(alloc, key, enc);
        defer { unsafe { alloc.free(key_bytes); } }
        return Hmac.init(alg, key_bytes);
    }

    pub fn update(*_, data: []const u8): *Hmac {
        _.inner.update(data);
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): !*Hmac {
        const bytes = try toArray(alloc, msg, enc);
        defer { unsafe { alloc.free(bytes); } }
        _.inner.update(bytes);
        return _;
    }

    pub fn digestInto(*_, out_buf: []u8): ![]const u8 {
        if (out_buf.len < _.out_size) {
            return error.BufferTooSmall;
        }
        let inner_digest: [64]u8 = [0; 64];
        const inner_len = _.inner.finalize(inner_digest[0.._.out_size]);
        _.outer.update(inner_digest[0..inner_len]);
        const final_len = _.outer.finalize(out_buf[0.._.out_size]);
        return out_buf[0..final_len];
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: ([]const u8)?): ![]u8 {
        let raw: [64]u8 = [0; 64];
        const slice = try _.digestInto(raw[0.._.out_size]);
        return encodeDigest(alloc, slice, enc);
    }

    pub fn digestHex(*_, alloc: std.mem.Allocator): ![]u8 {
        let raw: [64]u8 = [0; 64];
        const slice = try _.digestInto(raw[0.._.out_size]);
        return toHex(alloc, slice);
    }
};

pub fn hmac(alg: HmacAlg, key: []const u8): Hmac {
    return Hmac.init(alg, key);
}

pub fn hmacHex(alloc: std.mem.Allocator, alg: HmacAlg, key: []const u8, data: []const u8): ![]u8 {
    let h = Hmac.init(alg, key);
    * = h.update(data);
    return h.digestHex(alloc);
}
