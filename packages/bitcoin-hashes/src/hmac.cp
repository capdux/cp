// RFC 2104 Keyed-Hash Message Authentication Codes (`bitcoin_hashes::hmac`).
// Provides `HmacSha256`, `HmacSha512`, `HmacSha1`, and `HmacRipemd160` with
// streaming `HmacEngine`s, one-shot `cap:crypto` acceleration, and constant-time verification.

const std = @import("std");
import { hmacSha256Raw, hmacSha512Raw } from "cap:crypto";
import { ctEq20, ctEq32, ctEq64, secureZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexOptionalPrefix } from "./hex_codec.cp";
import { Sha256Hash, Sha256Engine, SHA256_LEN, SHA256_BLOCK_SIZE } from "./sha256.cp";
import { Sha512Hash, Sha512Engine, SHA512_LEN, SHA512_BLOCK_SIZE } from "./sha512.cp";
import { Sha1Hash, Sha1Engine, SHA1_LEN, SHA1_BLOCK_SIZE } from "./sha1.cp";
import { Ripemd160Hash, Ripemd160Engine, RIPEMD160_LEN, RIPEMD160_BLOCK_SIZE } from "./ripemd160.cp";

const IPAD: u8 = 0x36;
const OPAD: u8 = 0x5c;

// ============================================================================
// HMAC-SHA256
// ============================================================================

/// Streaming HMAC-SHA256 engine (`bitcoin_hashes::hmac::HmacEngine<sha256::Hash>`).
pub struct HmacSha256Engine {
    inner: Sha256Engine,
    outer: Sha256Engine,

    pub static fn init(key: []const u8): HmacSha256Engine {
        let key_block: [SHA256_BLOCK_SIZE]u8 = undefined;
        @memset(&key_block, 0);
        if (key.len > SHA256_BLOCK_SIZE) {
            const kh = Sha256Hash.hash(key);
            @memcpy(key_block[0..SHA256_LEN], &kh.bytes);
        } else if (key.len > 0) {
            @memcpy(key_block[0..key.len], key);
        }

        let ipad_block: [SHA256_BLOCK_SIZE]u8 = undefined;
        let opad_block: [SHA256_BLOCK_SIZE]u8 = undefined;
        for (i of 0..SHA256_BLOCK_SIZE) {
            ipad_block[i] = key_block[i] ^ IPAD;
            opad_block[i] = key_block[i] ^ OPAD;
        }
        secureZero(&key_block);

        let inner = Sha256Engine.init();
        inner.input(&ipad_block);
        secureZero(&ipad_block);

        let outer = Sha256Engine.init();
        outer.input(&opad_block);
        secureZero(&opad_block);

        return HmacSha256Engine{
            .inner = inner,
            .outer = outer,
        };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn inputByte(*_, b: u8) {
        _.inner.inputByte(b);
    }

    pub fn finalize(): HmacSha256 {
        const inner_hash = _.inner.finalize();
        let outer_copy = _.outer;
        outer_copy.input(&inner_hash.bytes);
        const mac = outer_copy.finalize();
        return HmacSha256{ .bytes = mac.bytes };
    }
}

/// 32-byte HMAC-SHA256 authentication tag (`bitcoin_hashes::hmac::Hmac<sha256::Hash>`).
pub struct HmacSha256 {
    pub bytes: [SHA256_LEN]u8,

    pub const LEN: usize = SHA256_LEN;

    /// Computes one-shot HMAC-SHA256(key, data) via `cap:crypto` (`hmacSha256Raw`).
    pub static fn compute(key: []const u8, data: []const u8): HmacSha256 {
        let out: [SHA256_LEN]u8 = undefined;
        hmacSha256Raw(&out, key, data);
        return HmacSha256{ .bytes = out };
    }

    pub static fn engine(key: []const u8): HmacSha256Engine {
        return HmacSha256Engine.init(key);
    }

    pub static fn fromEngine(eng: HmacSha256Engine): HmacSha256 {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA256_LEN]u8): HmacSha256 {
        return HmacSha256{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!HmacSha256 {
        if (slice.len != SHA256_LEN) return HashError.InvalidLength;
        let out: [SHA256_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return HmacSha256{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!HmacSha256 {
        let out: [SHA256_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return HmacSha256{ .bytes = out };
    }

    pub fn toByteArray(): [SHA256_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    /// Constant-time MAC verification against another `HmacSha256`.
    pub fn eql(other: HmacSha256): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    /// Recomputes HMAC-SHA256(key, data) and compares in constant time.
    pub fn verify(key: []const u8, data: []const u8): bool {
        const expected = HmacSha256.compute(key, data);
        return _.eql(expected);
    }
}

// ============================================================================
// HMAC-SHA512 (used by BIP-32 HD Wallets & BIP-39 PBKDF2)
// ============================================================================

/// Streaming HMAC-SHA512 engine (`bitcoin_hashes::hmac::HmacEngine<sha512::Hash>`).
pub struct HmacSha512Engine {
    inner: Sha512Engine,
    outer: Sha512Engine,

    pub static fn init(key: []const u8): HmacSha512Engine {
        let key_block: [SHA512_BLOCK_SIZE]u8 = undefined;
        @memset(&key_block, 0);
        if (key.len > SHA512_BLOCK_SIZE) {
            const kh = Sha512Hash.hash(key);
            @memcpy(key_block[0..SHA512_LEN], &kh.bytes);
        } else if (key.len > 0) {
            @memcpy(key_block[0..key.len], key);
        }

        let ipad_block: [SHA512_BLOCK_SIZE]u8 = undefined;
        let opad_block: [SHA512_BLOCK_SIZE]u8 = undefined;
        for (i of 0..SHA512_BLOCK_SIZE) {
            ipad_block[i] = key_block[i] ^ IPAD;
            opad_block[i] = key_block[i] ^ OPAD;
        }
        secureZero(&key_block);

        let inner = Sha512Engine.init();
        inner.input(&ipad_block);
        secureZero(&ipad_block);

        let outer = Sha512Engine.init();
        outer.input(&opad_block);
        secureZero(&opad_block);

        return HmacSha512Engine{
            .inner = inner,
            .outer = outer,
        };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn inputByte(*_, b: u8) {
        _.inner.inputByte(b);
    }

    pub fn finalize(): HmacSha512 {
        const inner_hash = _.inner.finalize();
        let outer_copy = _.outer;
        outer_copy.input(&inner_hash.bytes);
        const mac = outer_copy.finalize();
        return HmacSha512{ .bytes = mac.bytes };
    }
}

/// 64-byte HMAC-SHA512 authentication tag (`bitcoin_hashes::hmac::Hmac<sha512::Hash>`).
pub struct HmacSha512 {
    pub bytes: [SHA512_LEN]u8,

    pub const LEN: usize = SHA512_LEN;

    /// Computes one-shot HMAC-SHA512(key, data) via `cap:crypto` (`hmacSha512Raw`).
    pub static fn compute(key: []const u8, data: []const u8): HmacSha512 {
        let out: [SHA512_LEN]u8 = undefined;
        hmacSha512Raw(&out, key, data);
        return HmacSha512{ .bytes = out };
    }

    pub static fn engine(key: []const u8): HmacSha512Engine {
        return HmacSha512Engine.init(key);
    }

    pub static fn fromEngine(eng: HmacSha512Engine): HmacSha512 {
        return eng.finalize();
    }

    pub static fn fromByteArray(bytes: [SHA512_LEN]u8): HmacSha512 {
        return HmacSha512{ .bytes = bytes };
    }

    pub static fn fromSlice(slice: []const u8): HashError!HmacSha512 {
        if (slice.len != SHA512_LEN) return HashError.InvalidLength;
        let out: [SHA512_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return HmacSha512{ .bytes = out };
    }

    pub static fn fromHex(hex: []const u8): HashError!HmacSha512 {
        let out: [SHA512_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return HmacSha512{ .bytes = out };
    }

    pub fn toByteArray(): [SHA512_LEN]u8 {
        return _.bytes;
    }

    pub fn asSlice(*_): []const u8 {
        return &_.bytes;
    }

    pub fn toHex(): [128]u8 {
        let out: [128]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: HmacSha512): bool {
        const res = ctEq64(&_.bytes, &other.bytes);
        return res;
    }

    pub fn verify(key: []const u8, data: []const u8): bool {
        const expected = HmacSha512.compute(key, data);
        return _.eql(expected);
    }
}

// ============================================================================
// HMAC-SHA1 and HMAC-RIPEMD160
// ============================================================================

/// Streaming HMAC-SHA1 engine (`bitcoin_hashes::hmac::HmacEngine<sha1::Hash>`).
pub struct HmacSha1Engine {
    inner: Sha1Engine,
    outer: Sha1Engine,

    pub static fn init(key: []const u8): HmacSha1Engine {
        let key_block: [SHA1_BLOCK_SIZE]u8 = undefined;
        @memset(&key_block, 0);
        if (key.len > SHA1_BLOCK_SIZE) {
            const kh = Sha1Hash.hash(key);
            @memcpy(key_block[0..SHA1_LEN], &kh.bytes);
        } else if (key.len > 0) {
            @memcpy(key_block[0..key.len], key);
        }

        let ipad_block: [SHA1_BLOCK_SIZE]u8 = undefined;
        let opad_block: [SHA1_BLOCK_SIZE]u8 = undefined;
        for (i of 0..SHA1_BLOCK_SIZE) {
            ipad_block[i] = key_block[i] ^ IPAD;
            opad_block[i] = key_block[i] ^ OPAD;
        }
        secureZero(&key_block);

        let inner = Sha1Engine.init();
        inner.input(&ipad_block);
        secureZero(&ipad_block);

        let outer = Sha1Engine.init();
        outer.input(&opad_block);
        secureZero(&opad_block);

        return HmacSha1Engine{ .inner = inner, .outer = outer };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn finalize(): HmacSha1 {
        const inner_hash = _.inner.finalize();
        let outer_copy = _.outer;
        outer_copy.input(&inner_hash.bytes);
        return HmacSha1{ .bytes = outer_copy.finalize().bytes };
    }
}

/// 20-byte HMAC-SHA1 authentication tag.
pub struct HmacSha1 {
    pub bytes: [SHA1_LEN]u8,

    pub const LEN: usize = SHA1_LEN;

    pub static fn compute(key: []const u8, data: []const u8): HmacSha1 {
        let eng = HmacSha1Engine.init(key);
        eng.input(data);
        return eng.finalize();
    }

    pub fn toHex(): [40]u8 {
        let out: [40]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: HmacSha1): bool {
        const res = ctEq20(&_.bytes, &other.bytes);
        return res;
    }
}

/// Streaming HMAC-RIPEMD160 engine.
pub struct HmacRipemd160Engine {
    inner: Ripemd160Engine,
    outer: Ripemd160Engine,

    pub static fn init(key: []const u8): HmacRipemd160Engine {
        let key_block: [RIPEMD160_BLOCK_SIZE]u8 = undefined;
        @memset(&key_block, 0);
        if (key.len > RIPEMD160_BLOCK_SIZE) {
            const kh = Ripemd160Hash.hash(key);
            @memcpy(key_block[0..RIPEMD160_LEN], &kh.bytes);
        } else if (key.len > 0) {
            @memcpy(key_block[0..key.len], key);
        }

        let ipad_block: [RIPEMD160_BLOCK_SIZE]u8 = undefined;
        let opad_block: [RIPEMD160_BLOCK_SIZE]u8 = undefined;
        for (i of 0..RIPEMD160_BLOCK_SIZE) {
            ipad_block[i] = key_block[i] ^ IPAD;
            opad_block[i] = key_block[i] ^ OPAD;
        }
        secureZero(&key_block);

        let inner = Ripemd160Engine.init();
        inner.input(&ipad_block);
        secureZero(&ipad_block);

        let outer = Ripemd160Engine.init();
        outer.input(&opad_block);
        secureZero(&opad_block);

        return HmacRipemd160Engine{ .inner = inner, .outer = outer };
    }

    pub fn input(*_, data: []const u8) {
        _.inner.input(data);
    }

    pub fn finalize(): HmacRipemd160 {
        const inner_hash = _.inner.finalize();
        let outer_copy = _.outer;
        outer_copy.input(&inner_hash.bytes);
        return HmacRipemd160{ .bytes = outer_copy.finalize().bytes };
    }
}

/// 20-byte HMAC-RIPEMD160 authentication tag.
pub struct HmacRipemd160 {
    pub bytes: [RIPEMD160_LEN]u8,

    pub const LEN: usize = RIPEMD160_LEN;

    pub static fn compute(key: []const u8, data: []const u8): HmacRipemd160 {
        let eng = HmacRipemd160Engine.init(key);
        eng.input(data);
        return eng.finalize();
    }

    pub fn toHex(): [40]u8 {
        let out: [40]u8 = undefined;
        * = encodeHexLower(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn eql(other: HmacRipemd160): bool {
        const res = ctEq20(&_.bytes, &other.bytes);
        return res;
    }
}
