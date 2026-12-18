// SHA-256 hash type, streaming `Sha256Engine`, and `Midstate` (`bitcoin_hashes::sha256`).
// Reuses `cap:crypto` (`sha256Raw`) for one-shot hashing and provides a full streaming
// `Sha256Engine` supporting arbitrary `Midstate` initialization for BIP-340 tagged hashes
// and Bitcoin block-header midstate hashing.

const std = @import("std");
import { sha256Raw } from "cap:crypto";
import { ctEq32, cmpBytes, bytesAllZero, secureZero } from "./cmp.cp";
import { HashError, encodeHexLower, encodeHexUpper, decodeHexExact, decodeHexOptionalPrefix } from "./hex_codec.cp";

pub const SHA256_LEN: usize = 32;
pub const SHA256_BLOCK_SIZE: usize = 64;

/// Computes the 64 SHA-256 round constants at comptime or runtime using the standard cube-root
/// fractional bits of the first 64 primes.
const SHA256_K: [64]u32 = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

const SHA256_IV: [8]u32 = [
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
];

fn rotr32(x: u32, n: u5): u32 {
    return std.math.rotr(u32, x, n);
}

fn readBe32(buf: []const u8, off: usize): u32 {
    return (@as(u32, buf[off]) << 24)
        | (@as(u32, buf[off + 1]) << 16)
        | (@as(u32, buf[off + 2]) << 8)
        | @as(u32, buf[off + 3]);
}

fn writeBe32(dst: []u8, off: usize, v: u32) {
    dst[off] = @intCast((v >> 24) & 0xff);
    dst[off + 1] = @intCast((v >> 16) & 0xff);
    dst[off + 2] = @intCast((v >> 8) & 0xff);
    dst[off + 3] = @intCast(v & 0xff);
}

fn writeBe64(dst: []u8, off: usize, v: u64) {
    dst[off] = @intCast((v >> 56) & 0xff);
    dst[off + 1] = @intCast((v >> 48) & 0xff);
    dst[off + 2] = @intCast((v >> 40) & 0xff);
    dst[off + 3] = @intCast((v >> 32) & 0xff);
    dst[off + 4] = @intCast((v >> 24) & 0xff);
    dst[off + 5] = @intCast((v >> 16) & 0xff);
    dst[off + 6] = @intCast((v >> 8) & 0xff);
    dst[off + 7] = @intCast(v & 0xff);
}

/// Compresses a single 64-byte SHA-256 block into `state`.
pub fn sha256CompressBlock(state: *[8]u32, block: []const u8) {
    let w: [64]u32 = undefined;
    for (i of 0..16) {
        w[i] = readBe32(block, @as(usize, @intCast(i)) * 4);
    }
    for (i of 16..64) {
        const s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] +% s0 +% w[i - 7] +% s1;
    }

    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];
    let f = state[5];
    let g = state[6];
    let h = state[7];

    for (i of 0..64) {
        const S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        const ch = (e & f) ^ ((~e) & g);
        const temp1 = h +% S1 +% ch +% SHA256_K[i] +% w[i];
        const S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        const maj = (a & b) ^ (a & c) ^ (b & c);
        const temp2 = S0 +% maj;

        h = g;
        g = f;
        f = e;
        e = d +% temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 +% temp2;
    }

    state[0] +%= a;
    state[1] +%= b;
    state[2] +%= c;
    state[3] +%= d;
    state[4] +%= e;
    state[5] +%= f;
    state[6] +%= g;
    state[7] +%= h;
}

/// Intermediate SHA-256 compression state (32 bytes + bytes-hashed count).
/// Used for BIP-340 tagged hash precomputation (`Midstate.hashTag`) and Bitcoin mining.
pub struct Midstate {
    pub bytes: [SHA256_LEN]u8,
    pub bytes_hashed: u64,

    pub static fn fromByteArray(bytes: [SHA256_LEN]u8, bytes_hashed: u64): Midstate {
        return Midstate{
            .bytes = bytes,
            .bytes_hashed = bytes_hashed,
        };
    }

    pub static fn fromSlice(slice: []const u8, bytes_hashed: u64): HashError!Midstate {
        if (slice.len != SHA256_LEN) return HashError.InvalidLength;
        let out: [SHA256_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Midstate{ .bytes = out, .bytes_hashed = bytes_hashed };
    }

    /// Computes the BIP-340 tagged hash midstate: `SHA256(tag) || SHA256(tag)` (64 bytes hashed).
    pub static fn hashTag(tag: []const u8): Midstate {
        let tag_hash: [32]u8 = undefined;
        sha256Raw(&tag_hash, tag);
        let engine = Sha256Engine.init();
        engine.input(&tag_hash);
        engine.input(&tag_hash);
        return engine.midstate();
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

    pub fn eql(other: Midstate): bool {
        const eq = ctEq32(&_.bytes, &other.bytes);
        return _.bytes_hashed == other.bytes_hashed && eq;
    }
}

/// Streaming SHA-256 hash engine (`bitcoin_hashes::sha256::HashEngine`).
pub struct Sha256Engine {
    state: [8]u32,
    buf: [SHA256_BLOCK_SIZE]u8,
    buf_len: usize,
    total_bytes: u64,

    pub static fn init(): Sha256Engine {
        return Sha256Engine{
            .state = SHA256_IV,
            .buf = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            .buf_len = 0,
            .total_bytes = 0,
        };
    }

    /// Initializes a `Sha256Engine` from a precomputed `Midstate`.
    pub static fn fromMidstate(ms: Midstate): Sha256Engine {
        let st: [8]u32 = undefined;
        for (i of 0..8) {
            st[i] = readBe32(&ms.bytes, @as(usize, @intCast(i)) * 4);
        }
        return Sha256Engine{
            .state = st,
            .buf = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            .buf_len = 0,
            .total_bytes = ms.bytes_hashed,
        };
    }

    /// Feeds arbitrary bytes into the streaming SHA-256 state.
    pub fn input(*_, data: []const u8) {
        if (data.len == 0) return;
        _.total_bytes += @as(u64, data.len);
        let pos: usize = 0;

        if (_.buf_len > 0) {
            const need = SHA256_BLOCK_SIZE - _.buf_len;
            const take = if (data.len < need) data.len else need;
            @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
            _.buf_len += take;
            pos += take;
            if (_.buf_len == SHA256_BLOCK_SIZE) {
                sha256CompressBlock(&_.state, &_.buf);
                _.buf_len = 0;
            }
        }

        while (pos + SHA256_BLOCK_SIZE <= data.len) {
            sha256CompressBlock(&_.state, data[pos .. pos + SHA256_BLOCK_SIZE]);
            pos += SHA256_BLOCK_SIZE;
        }

        const rem = data.len - pos;
        if (rem > 0) {
            @memcpy(_.buf[0..rem], data[pos..data.len]);
            _.buf_len = rem;
        }
    }

    /// Feeds a single byte into the streaming engine.
    pub fn inputByte(*_, b: u8) {
        const arr: [1]u8 = [b];
        _.input(&arr);
    }

    /// Feeds a little-endian `u32` into the streaming engine.
    pub fn inputU32Le(*_, v: u32) {
        const b: [4]u8 = [
            @intCast(v & 0xff),
            @intCast((v >> 8) & 0xff),
            @intCast((v >> 16) & 0xff),
            @intCast((v >> 24) & 0xff),
        ];
        _.input(&b);
    }

    /// Feeds a little-endian `u64` into the streaming engine.
    pub fn inputU64Le(*_, v: u64) {
        const b: [8]u8 = [
            @intCast(v & 0xff),
            @intCast((v >> 8) & 0xff),
            @intCast((v >> 16) & 0xff),
            @intCast((v >> 24) & 0xff),
            @intCast((v >> 32) & 0xff),
            @intCast((v >> 40) & 0xff),
            @intCast((v >> 48) & 0xff),
            @intCast((v >> 56) & 0xff),
        ];
        _.input(&b);
    }

    /// Returns total bytes absorbed so far.
    pub fn nBytesHashed(): u64 {
        return _.total_bytes;
    }

    /// Extracts the current 32-byte `Midstate` (valid when `nBytesHashed() % 64 == 0`).
    pub fn midstate(): Midstate {
        let out: [SHA256_LEN]u8 = undefined;
        for (i of 0..8) {
            writeBe32(&out, @as(usize, @intCast(i)) * 4, _.state[i]);
        }
        return Midstate.fromByteArray(out, _.total_bytes);
    }

    /// Finalizes the hash (without mutating the original engine) and returns `Sha256Hash`.
    pub fn finalize(): Sha256Hash {
        let st = _.state;
        let pad: [SHA256_BLOCK_SIZE]u8 = undefined;
        @memset(&pad, 0);
        if (_.buf_len > 0) {
            @memcpy(pad[0.._.buf_len], _.buf[0.._.buf_len]);
        }
        pad[_.buf_len] = 0x80;

        if (_.buf_len >= 56) {
            sha256CompressBlock(&st, &pad);
            @memset(&pad, 0);
        }
        const bit_len: u64 = _.total_bytes * 8;
        writeBe64(&pad, 56, bit_len);
        sha256CompressBlock(&st, &pad);

        let digest: [SHA256_LEN]u8 = undefined;
        for (i of 0..8) {
            writeBe32(&digest, @as(usize, @intCast(i)) * 4, st[i]);
        }
        return Sha256Hash{ .bytes = digest };
    }

    /// Resets the engine back to the initial SHA-256 IV.
    pub fn reset(*_) {
        _.state = SHA256_IV;
        _.buf_len = 0;
        _.total_bytes = 0;
        secureZero(&_.buf);
    }
}

/// 32-byte SHA-256 digest (`bitcoin_hashes::sha256::Hash`).
pub struct Sha256Hash {
    pub bytes: [SHA256_LEN]u8,

    pub const LEN: usize = SHA256_LEN;
    pub const DISPLAY_BACKWARD: bool = false;

    /// Computes SHA-256 of `data` using `cap:crypto` (`sha256Raw`).
    pub static fn hash(data: []const u8): Sha256Hash {
        let out: [SHA256_LEN]u8 = undefined;
        sha256Raw(&out, data);
        return Sha256Hash{ .bytes = out };
    }

    /// Computes SHA-256 of the concatenation `a || b`.
    pub static fn hashTwo(a: []const u8, b: []const u8): Sha256Hash {
        let eng = Sha256Engine.init();
        eng.input(a);
        eng.input(b);
        return eng.finalize();
    }

    /// Returns a fresh streaming `Sha256Engine`.
    pub static fn engine(): Sha256Engine {
        return Sha256Engine.init();
    }

    /// Finalizes a `Sha256Engine` into a `Sha256Hash`.
    pub static fn fromEngine(eng: Sha256Engine): Sha256Hash {
        return eng.finalize();
    }

    /// Constructs a `Sha256Hash` from a raw 32-byte array.
    pub static fn fromByteArray(bytes: [SHA256_LEN]u8): Sha256Hash {
        return Sha256Hash{ .bytes = bytes };
    }

    /// Constructs a `Sha256Hash` from a 32-byte slice.
    pub static fn fromSlice(slice: []const u8): HashError!Sha256Hash {
        if (slice.len != SHA256_LEN) return HashError.InvalidLength;
        let out: [SHA256_LEN]u8 = undefined;
        @memcpy(&out, slice);
        return Sha256Hash{ .bytes = out };
    }

    /// Parses a 64-character forward-order hexadecimal string (optional `0x` prefix).
    pub static fn fromHex(hex: []const u8): HashError!Sha256Hash {
        let out: [SHA256_LEN]u8 = undefined;
        try decodeHexOptionalPrefix(hex, &out, false);
        return Sha256Hash{ .bytes = out };
    }

    /// Returns the all-zero 32-byte hash.
    pub static fn allZeros(): Sha256Hash {
        return Sha256Hash{ .bytes = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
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

    pub fn toUpperHex(): [64]u8 {
        let out: [64]u8 = undefined;
        * = encodeHexUpper(&_.bytes, &out) catch unreachable;
        return out;
    }

    pub fn isAllZeros(): bool {
        const res = bytesAllZero(&_.bytes);
        return res;
    }

    pub fn eql(other: Sha256Hash): bool {
        const res = ctEq32(&_.bytes, &other.bytes);
        return res;
    }

    pub fn cmp(other: Sha256Hash): std.math.Order {
        const res = cmpBytes(&_.bytes, &other.bytes);
        return res;
    }

    /// Counts leading zero bits in big-endian order (proof-of-work / difficulty helper).
    pub fn leadingZeroBits(): u16 {
        let bits: u16 = 0;
        for (i of 0..SHA256_LEN) {
            if (_.bytes[i] == 0) {
                bits += 8;
            } else {
                bits += @as(u16, @clz(_.bytes[i]));
                break;
            }
        }
        return bits;
    }

    /// Bitwise XOR of two SHA-256 digests.
    pub fn bitXor(other: Sha256Hash): Sha256Hash {
        let out: [SHA256_LEN]u8 = undefined;
        for (i of 0..SHA256_LEN) {
            out[i] = _.bytes[i] ^ other.bytes[i];
        }
        return Sha256Hash{ .bytes = out };
    }
}
