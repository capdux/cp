// packages/elliptic/src/utils.cp
// Utility functions for elliptic: hex/byte encoding, w-NAF, JSF, cached properties, and RFC 6979 HMAC-DRBG

const std = @import("std");
import { BigUint, BigIntError } from "./bigint_mod.cp";

pub const EllipticError = error{
    AssertionFailed,
    InvalidHex,
    InvalidEncoding,
    InvalidCurve,
    UnknownCurve,
    InvalidPoint,
    InvalidSignature,
    InvalidDER,
    InvalidPrivateKey,
    InvalidPublicKey,
    InvalidRecoveryParam,
    RecoveryFailed,
    NotSupported,
    OutOfMemory,
};

pub enum Encoding {
    Hex,
    Raw,
    Utf8,
}

pub enum HashKind {
    Sha256,
    Sha384,
    Sha512,

    pub fn digestLen(): usize {
        return switch (_) {
            .Sha256 => 32,
            .Sha384 => 48,
            .Sha512 => 64,
        };
    }

    pub fn hmacStrengthBytes(): usize {
        return switch (_) {
            .Sha256 => 24,
            .Sha384 => 32,
            .Sha512 => 32,
        };
    }
}

pub fn assertCond(cond: bool): void! {
    if (!cond) {
        return EllipticError.AssertionFailed;
    }
}

pub fn hexNibble(c: u8): u8! {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return EllipticError.InvalidHex;
}

pub fn zero2(alloc: std.mem.Allocator, word: string): ([]u8)! {
    if (word.len == 1) {
        let out = try unsafe { alloc.alloc(u8, 2) };
        out[0] = '0';
        out[1] = word[0];
        return out;
    }
    return unsafe { alloc.dupe(u8, word) };
}

pub fn toHex(alloc: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, bytes.len * 2) };
    const digits = "0123456789abcdef";
    for (i of 0..bytes.len) {
        const b = bytes[i];
        out[i * 2] = digits[b >> 4];
        out[i * 2 + 1] = digits[b & 0x0f];
    }
    return out;
}

pub fn toHexUpper(alloc: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, bytes.len * 2) };
    const digits = "0123456789ABCDEF";
    for (i of 0..bytes.len) {
        const b = bytes[i];
        out[i * 2] = digits[b >> 4];
        out[i * 2 + 1] = digits[b & 0x0f];
    }
    return out;
}

pub fn toArray(alloc: std.mem.Allocator, msg: []const u8, enc: Encoding): ([]u8)! {
    if (enc == .Hex) {
        let s = msg;
        if (s.len >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
            s = s[2..];
        }
        // Count non-whitespace hex characters
        let hex_len: usize = 0;
        for (i of 0..s.len) {
            const c = s[i];
            if (c != ' ' && c != '\t' && c != '\n' && c != '\r') {
                hex_len += 1;
            }
        }
        const byte_len = (hex_len + 1) / 2;
        let out = try unsafe { alloc.alloc(u8, byte_len) };
        errdefer { unsafe { alloc.free(out); } }
        let out_idx: usize = 0;
        let high_pending = (hex_len & 1) == 1;
        let high_nib: u8 = 0;
        for (i of 0..s.len) {
            const c = s[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
            const nib = try hexNibble(c);
            if (high_pending) {
                out[out_idx] = (high_nib << 4) | nib;
                out_idx += 1;
                high_pending = false;
                high_nib = 0;
            } else {
                high_nib = nib;
                high_pending = true;
            }
        }
        return out;
    }
    return unsafe { alloc.dupe(u8, msg) };
}

pub fn encode(alloc: std.mem.Allocator, arr: []const u8, enc: Encoding): ([]u8)! {
    if (enc == .Hex) {
        return toHex(alloc, arr);
    }
    return unsafe { alloc.dupe(u8, arr) };
}

pub fn parseBytes(alloc: std.mem.Allocator, hex_or_raw: []const u8, is_hex: bool): ([]u8)! {
    if (is_hex) {
        return toArray(alloc, hex_or_raw, .Hex);
    }
    return unsafe { alloc.dupe(u8, hex_or_raw) };
}

pub fn intFromLE(bytes: []const u8): BigUint {
    return BigUint.fromBytesLE(bytes);
}

pub fn intFromBE(bytes: []const u8): BigUint {
    return BigUint.fromBytesBE(bytes);
}

// Represent num in a w-NAF (windowed Non-Adjacent Form)
pub struct NafResult {
    pub digits: [642]i16,
    pub len: usize,
}

pub fn getNAF(num: BigUint, w: u4, bits: usize): NafResult {
    const num_bits = num.bitLength();
    const max_len = (if (num_bits > bits) num_bits else bits) + 1;
    const clamped_len = if (max_len > 642) 642 else max_len;
    let res = NafResult{ digits: [0; 642], len: clamped_len };

    const ws: i64 = @as(i64, 1) << (@as(u6, w) + 1);
    const half_ws: i64 = ws >> 1;
    const mask: u64 = @intCast(ws - 1);
    let k = num;

    for (i of 0..clamped_len) {
        let z: i16 = 0;
        if (k.isOdd()) {
            const mod_val: i64 = @intCast(k.andLow(mask));
            if (mod_val > half_ws - 1) {
                z = @intCast(mod_val - ws);
                const add_v: u64 = @intCast(-z);
                k = k.addU64(add_v);
            } else {
                z = @intCast(mod_val);
                const sub_v: u64 = @intCast(z);
                k = k.subU64(sub_v);
            }
        }
        res.digits[i] = z;
        k = k.shr1();
    }
    return res;
}

// Represent k1, k2 in Joint Sparse Form (JSF)
pub struct JsfResult {
    pub u1: [642]i8,
    pub u2: [642]i8,
    pub len: usize,
}

pub fn getJSF(k1_in: BigUint, k2_in: BigUint): JsfResult {
    let res = JsfResult{
        u1: [0; 642],
        u2: [0; 642],
        len: 0,
    };

    let k1 = k1_in;
    let k2 = k2_in;
    let d1: i32 = 0;
    let d2: i32 = 0;

    while ((!k1.isZero() || d1 != 0 || !k2.isZero() || d2 != 0) && res.len < 642) {
        let m14: i32 = (@as(i32, @intCast(k1.andLow(3))) + d1) & 3;
        let m24: i32 = (@as(i32, @intCast(k2.andLow(3))) + d2) & 3;
        if (m14 == 3) m14 = -1;
        if (m24 == 3) m24 = -1;

        let u1_val: i32 = 0;
        if ((m14 & 1) != 0) {
            const m8: i32 = (@as(i32, @intCast(k1.andLow(7))) + d1) & 7;
            if ((m8 == 3 || m8 == 5) && m24 == 2) {
                u1_val = -m14;
            } else {
                u1_val = m14;
            }
        }

        let u2_val: i32 = 0;
        if ((m24 & 1) != 0) {
            const m8: i32 = (@as(i32, @intCast(k2.andLow(7))) + d2) & 7;
            if ((m8 == 3 || m8 == 5) && m14 == 2) {
                u2_val = -m24;
            } else {
                u2_val = m24;
            }
        }

        res.u1[res.len] = @intCast(u1_val);
        res.u2[res.len] = @intCast(u2_val);
        res.len += 1;

        if (2 * d1 == u1_val + 1) d1 = 1 - d1;
        if (2 * d2 == u2_val + 1) d2 = 1 - d2;
        k1 = k1.shr1();
        k2 = k2.shr1();
    }

    return res;
}

// Statically-typed cached property container (equivalent to JS cachedProperty)
pub struct CachedBytes64 {
    pub buf: [64]u8,
    pub len: usize,
    pub valid: bool,

    pub static fn empty(): CachedBytes64 {
        return CachedBytes64{ buf: [0; 64], len: 0, valid: false };
    }

    pub fn set(*_, data: []const u8) {
        const n = if (data.len > 64) 64 else data.len;
        @memcpy(_.buf[0..n], data[0..n]);
        _.len = n;
        _.valid = true;
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }
}

// RFC 6979 / NIST SP 800-90A HMAC-DRBG for deterministic ECDSA nonces & keygen
pub struct HmacDrbg {
    pub hash_kind: HashKind,
    pub k_buf: [64]u8,
    pub v_buf: [64]u8,
    pub out_len: usize,

    pub static fn init(hash_kind: HashKind, entropy: []const u8, nonce: []const u8, pers: ([]const u8)?): HmacDrbg {
        const dlen = hash_kind.digestLen();
        let drbg = HmacDrbg{
            hash_kind: hash_kind,
            k_buf: [0x00; 64],
            v_buf: [0x01; 64],
            out_len: dlen,
        };
        drbg.updateWithParts(entropy, nonce, pers);
        return drbg;
    }

    fn hmacParts(key: []const u8, p1: []const u8, p2: []const u8, p3: []const u8, p4: []const u8, p5: []const u8, out: []u8) {
        switch (_.hash_kind) {
            .Sha256 => {
                let h = std.crypto.auth.hmac.sha2.HmacSha256.init(key);
                if (p1.len > 0) h.update(p1);
                if (p2.len > 0) h.update(p2);
                if (p3.len > 0) h.update(p3);
                if (p4.len > 0) h.update(p4);
                if (p5.len > 0) h.update(p5);
                let tmp: [32]u8 = undefined;
                h.final(&tmp);
                @memcpy(out[0..32], tmp[0..32]);
            },
            .Sha384 => {
                let h = std.crypto.auth.hmac.sha2.HmacSha384.init(key);
                if (p1.len > 0) h.update(p1);
                if (p2.len > 0) h.update(p2);
                if (p3.len > 0) h.update(p3);
                if (p4.len > 0) h.update(p4);
                if (p5.len > 0) h.update(p5);
                let tmp: [48]u8 = undefined;
                h.final(&tmp);
                @memcpy(out[0..48], tmp[0..48]);
            },
            .Sha512 => {
                let h = std.crypto.auth.hmac.sha2.HmacSha512.init(key);
                if (p1.len > 0) h.update(p1);
                if (p2.len > 0) h.update(p2);
                if (p3.len > 0) h.update(p3);
                if (p4.len > 0) h.update(p4);
                if (p5.len > 0) h.update(p5);
                let tmp: [64]u8 = undefined;
                h.final(&tmp);
                @memcpy(out[0..64], tmp[0..64]);
            },
        }
    }

    pub fn updateWithParts(*_, entropy: []const u8, nonce: []const u8, pers: ([]const u8)?) {
        const n = _.out_len;
        const zero_byte: [1]u8 = [0x00];
        const one_byte: [1]u8 = [0x01];
        const empty: [0]u8 = [];
        const p_slice: []const u8 = pers orelse empty[0..0];

        let new_k: [64]u8 = [0; 64];
        _.hmacParts(_.k_buf[0..n], _.v_buf[0..n], zero_byte[0..1], entropy, nonce, p_slice, new_k[0..n]);
        @memcpy(_.k_buf[0..n], new_k[0..n]);

        let new_v: [64]u8 = [0; 64];
        _.hmacParts(_.k_buf[0..n], _.v_buf[0..n], empty[0..0], empty[0..0], empty[0..0], empty[0..0], new_v[0..n]);
        @memcpy(_.v_buf[0..n], new_v[0..n]);

        if (entropy.len == 0 && nonce.len == 0 && p_slice.len == 0) {
            return;
        }

        _.hmacParts(_.k_buf[0..n], _.v_buf[0..n], one_byte[0..1], entropy, nonce, p_slice, new_k[0..n]);
        @memcpy(_.k_buf[0..n], new_k[0..n]);

        _.hmacParts(_.k_buf[0..n], _.v_buf[0..n], empty[0..0], empty[0..0], empty[0..0], empty[0..0], new_v[0..n]);
        @memcpy(_.v_buf[0..n], new_v[0..n]);
    }

    pub fn generate(*_, out: []u8) {
        const n = _.out_len;
        const empty: [0]u8 = [];
        let pos: usize = 0;
        while (pos < out.len) {
            let new_v: [64]u8 = [0; 64];
            _.hmacParts(_.k_buf[0..n], _.v_buf[0..n], empty[0..0], empty[0..0], empty[0..0], empty[0..0], new_v[0..n]);
            @memcpy(_.v_buf[0..n], new_v[0..n]);
            const rem = out.len - pos;
            const take = if (n < rem) n else rem;
            @memcpy(out[pos .. pos + take], _.v_buf[0..take]);
            pos += take;
        }
        _.updateWithParts(empty[0..0], empty[0..0], null);
    }
}

pub fn randomBytesBuf(out: []u8) {
    if (out.len == 0) return;
    * = std.os.linux.getrandom(out.ptr, out.len, 0);
}

pub fn hashMessage(kind: HashKind, data: []const u8, out: []u8): usize {
    switch (kind) {
        .Sha256 => {
            let tmp: [32]u8 = undefined;
            std.crypto.hash.sha2.Sha256.hash(data, &tmp, .{});
            @memcpy(out[0..32], tmp[0..32]);
            return 32;
        },
        .Sha384 => {
            let tmp: [48]u8 = undefined;
            std.crypto.hash.sha2.Sha384.hash(data, &tmp, .{});
            @memcpy(out[0..48], tmp[0..48]);
            return 48;
        },
        .Sha512 => {
            let tmp: [64]u8 = undefined;
            std.crypto.hash.sha2.Sha512.hash(data, &tmp, .{});
            @memcpy(out[0..64], tmp[0..64]);
            return 64;
        },
    }
}
