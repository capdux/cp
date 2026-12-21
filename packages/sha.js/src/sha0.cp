// Pure CP FIPS 180-0 SHA-0 implementation (parity with npm sha.js/sha.js)
const std = @import("std");
import {
    Encoding,
    decodeInput,
    formatDigest,
    formatDigestHexInto,
    verifyDigestHex,
    readBeU32,
    writeBeU32,
} from "./hash.cp";

const K0: u32 = 0x5a827999;
const K1: u32 = 0x6ed9eba1;
const K2: u32 = 0x8f1bbcdc;
const K3: u32 = 0xca62c1d6;

fn rotl5(x: u32): u32 {
    return (x << 5) | (x >> 27);
}

fn rotl30(x: u32): u32 {
    return (x << 30) | (x >> 2);
}

fn roundK(s: usize): u32 {
    if (s == 0) return K0;
    if (s == 1) return K1;
    if (s == 2) return K2;
    return K3;
}

fn roundFt(s: usize, b: u32, c: u32, d: u32): u32 {
    if (s == 0) return (b & c) | ((~b) & d);
    if (s == 2) return (b & c) | (b & d) | (c & d);
    return b ^ c ^ d;
}

pub struct Sha0 {
    a: u32 = 0x67452301,
    b: u32 = 0xefcdab89,
    c: u32 = 0x98badcfe,
    d: u32 = 0x10325476,
    e: u32 = 0xc3d2e1f0,
    block: [64]u8 = std.mem.zeroes([64]u8),
    total_len: u64 = 0,

    pub const DIGEST_LENGTH: usize = 20;
    pub const BLOCK_SIZE: usize = 64;

    pub static fn init(): Sha0 {
        return Sha0 {};
    }

    pub fn reset(*_) {
        _.a = 0x67452301;
        _.b = 0xefcdab89;
        _.c = 0x98badcfe;
        _.d = 0x10325476;
        _.e = 0xc3d2e1f0;
        _.total_len = 0;
        _.block = std.mem.zeroes([64]u8);
    }

    pub fn clone(): Sha0 {
        return _.*;
    }

    fn compress(*_, m: *const [64]u8) {
        let w: [80]u32 = undefined;
        for (i of 0..16) {
            w[i] = readBeU32(m[0..], @as(usize, @intCast(i)) * 4);
        }
        for (i of 16..80) {
            w[i] = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
        }
        let a = _.a;
        let b = _.b;
        let c = _.c;
        let d = _.d;
        let e = _.e;
        for (j of 0..80) {
            const s = @as(usize, @intCast(j)) / 20;
            const t = rotl5(a) +% roundFt(s, b, c, d) +% e +% w[j] +% roundK(s);
            e = d;
            d = c;
            c = rotl30(b);
            b = a;
            a = t;
        }
        _.a +%= a;
        _.b +%= b;
        _.c +%= c;
        _.d +%= d;
        _.e +%= e;
    }

    pub fn update(*_, data: []const u8): *Sha0 {
        let offset: usize = 0;
        let accum: u64 = _.total_len;
        while (offset < data.len) {
            const assigned: usize = @intCast(accum % 64);
            const rem = @min(data.len - offset, 64 - assigned);
            for (i of 0..rem) {
                const iu: usize = @intCast(i);
                _.block[assigned + iu] = data[offset + iu];
            }
            accum += rem;
            offset += rem;
            if (accum % 64 == 0) {
                const blk_copy = _.block;
                _.compress(&blk_copy);
            }
        }
        _.total_len += data.len;
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*Sha0)! {
        const decoded = try decodeInput(alloc, data, enc);
        defer { unsafe { alloc.free(decoded); } }
        return _.update(decoded);
    }

    pub fn finalRaw(*_): [20]u8 {
        const rem: usize = @intCast(_.total_len % 64);
        _.block[rem] = 0x80;
        let zi: usize = rem + 1;
        while (zi < 64) : (zi += 1) {
            _.block[zi] = 0;
        }
        if (rem >= 56) {
            const blk_copy = _.block;
            _.compress(&blk_copy);
            _.block = std.mem.zeroes([64]u8);
        }
        const bits: u64 = _.total_len * 8;
        writeBeU32(_.block[0..], 56, @truncate(bits >> 32));
        writeBeU32(_.block[0..], 60, @truncate(bits));
        const final_blk = _.block;
        _.compress(&final_blk);

        let out: [20]u8 = undefined;
        writeBeU32(out[0..], 0, _.a);
        writeBeU32(out[0..], 4, _.b);
        writeBeU32(out[0..], 8, _.c);
        writeBeU32(out[0..], 12, _.d);
        writeBeU32(out[0..], 16, _.e);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        const raw = _.finalRaw();
        return formatDigest(alloc, raw[0..], enc);
    }

    pub fn digestHexInto(*_, out: *[40]u8): []u8 {
        const raw = _.finalRaw();
        return formatDigestHexInto(raw[0..], out[0..]);
    }

    pub fn verifyHex(*_, expected_hex: []const u8): bool {
        const raw = _.finalRaw();
        return verifyDigestHex(raw[0..], expected_hex);
    }
}

pub fn sha0Raw(data: []const u8): [20]u8 {
    let h = Sha0.init();
    * = h.update(data);
    return h.finalRaw();
}

pub fn sha0Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    let h = Sha0.init();
    * = h.update(data);
    return h.digest(alloc, .hex);
}
