// Runtime-dispatched digest registry, single-pass `MultiHasher`, Bitcoin `CompactSize`
// varint codec, and iterative `HashChain` utilities.

const std = @import("std");
import { fixedTimeEq } from "./cmp.cp";
import { HashError, encodeHexLower, decodeHexExact, decodeHexReversedExact } from "./hex_codec.cp";
import { Sha256Hash, Sha256Engine } from "./sha256.cp";
import { Sha256dHash, Sha256dEngine } from "./sha256d.cp";
import { Sha512Hash, Sha512_256Hash, Sha384Hash } from "./sha512.cp";
import { Sha3_256Hash } from "./sha3_256.cp";
import { Sha1Hash, Sha1Engine } from "./sha1.cp";
import { Ripemd160Hash, Ripemd160Engine, Hash160, Hash160Engine } from "./ripemd160.cp";
import { SipHash24 } from "./siphash24.cp";

/// Runtime-selectable Bitcoin hash algorithm identifier.
pub enum HashAlg {
    Sha256,
    Sha256d,
    Sha512,
    Sha512_256,
    Sha384,
    Sha3_256,
    Sha1,
    Ripemd160,
    Hash160,
    SipHash24,

    /// Returns the output digest length in bytes for this algorithm.
    pub fn digestLen(): usize {
        return switch (_) {
            .Sha256, .Sha256d, .Sha512_256, .Sha3_256 => 32,
            .Sha512 => 64,
            .Sha384 => 48,
            .Sha1, .Ripemd160, .Hash160 => 20,
            .SipHash24 => 8,
        };
    }

    /// Returns the internal compression block size in bytes.
    pub fn blockSize(): usize {
        return switch (_) {
            .Sha256, .Sha256d, .Sha1, .Ripemd160, .Hash160 => 64,
            .Sha512, .Sha512_256, .Sha384 => 128,
            .Sha3_256 => 136,
            .SipHash24 => 8,
        };
    }

    /// Returns true if the canonical Bitcoin display format reverses byte order.
    pub fn displayBackward(): bool {
        return _ == HashAlg.Sha256d;
    }

    /// Returns canonical lowercase algorithm name.
    pub fn name(): []const u8 {
        return switch (_) {
            .Sha256 => "sha256",
            .Sha256d => "sha256d",
            .Sha512 => "sha512",
            .Sha512_256 => "sha512_256",
            .Sha384 => "sha384",
            .Sha3_256 => "sha3_256",
            .Sha1 => "sha1",
            .Ripemd160 => "ripemd160",
            .Hash160 => "hash160",
            .SipHash24 => "siphash24",
        };
    }

    /// Parses an algorithm name string into `HashAlg`.
    pub static fn fromName(s: []const u8): HashAlg? {
        if (std.mem.eql(u8, s, "sha256") || std.mem.eql(u8, s, "sha-256")) return HashAlg.Sha256;
        if (std.mem.eql(u8, s, "sha256d") || std.mem.eql(u8, s, "hash256")) return HashAlg.Sha256d;
        if (std.mem.eql(u8, s, "sha512") || std.mem.eql(u8, s, "sha-512")) return HashAlg.Sha512;
        if (std.mem.eql(u8, s, "sha512_256") || std.mem.eql(u8, s, "sha512/256")) return HashAlg.Sha512_256;
        if (std.mem.eql(u8, s, "sha384") || std.mem.eql(u8, s, "sha-384")) return HashAlg.Sha384;
        if (std.mem.eql(u8, s, "sha3_256") || std.mem.eql(u8, s, "sha3-256")) return HashAlg.Sha3_256;
        if (std.mem.eql(u8, s, "sha1") || std.mem.eql(u8, s, "sha-1")) return HashAlg.Sha1;
        if (std.mem.eql(u8, s, "ripemd160") || std.mem.eql(u8, s, "ripemd-160")) return HashAlg.Ripemd160;
        if (std.mem.eql(u8, s, "hash160")) return HashAlg.Hash160;
        if (std.mem.eql(u8, s, "siphash24") || std.mem.eql(u8, s, "siphash-2-4")) return HashAlg.SipHash24;
        return null;
    }
}

/// Fixed-capacity buffer holding any digest up to 64 bytes (`SHA-512`).
pub struct DynamicDigest {
    pub alg: HashAlg,
    pub buf: [64]u8,
    pub len: usize,

    /// Computes a digest for `alg` over `data` in a single call.
    pub static fn compute(alg: HashAlg, data: []const u8): DynamicDigest {
        let out: [64]u8 = undefined;
        @memset(&out, 0);
        let len: usize = 0;
        switch (alg) {
            .Sha256 => {
                const h = Sha256Hash.hash(data);
                @memcpy(out[0..32], &h.bytes);
                len = 32;
            },
            .Sha256d => {
                const h = Sha256dHash.hash(data);
                @memcpy(out[0..32], &h.bytes);
                len = 32;
            },
            .Sha512 => {
                const h = Sha512Hash.hash(data);
                @memcpy(out[0..64], &h.bytes);
                len = 64;
            },
            .Sha512_256 => {
                const h = Sha512_256Hash.hash(data);
                @memcpy(out[0..32], &h.bytes);
                len = 32;
            },
            .Sha384 => {
                const h = Sha384Hash.hash(data);
                @memcpy(out[0..48], &h.bytes);
                len = 48;
            },
            .Sha3_256 => {
                const h = Sha3_256Hash.hash(data);
                @memcpy(out[0..32], &h.bytes);
                len = 32;
            },
            .Sha1 => {
                const h = Sha1Hash.hash(data);
                @memcpy(out[0..20], &h.bytes);
                len = 20;
            },
            .Ripemd160 => {
                const h = Ripemd160Hash.hash(data);
                @memcpy(out[0..20], &h.bytes);
                len = 20;
            },
            .Hash160 => {
                const h = Hash160.hash(data);
                @memcpy(out[0..20], &h.bytes);
                len = 20;
            },
            .SipHash24 => {
                const h = SipHash24.hash(data);
                @memcpy(out[0..8], &h.bytes);
                len = 8;
            },
        }
        return DynamicDigest{ .alg = alg, .buf = out, .len = len };
    }

    pub fn asSlice(*_): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn eql(other: DynamicDigest): bool {
        if (_.alg != other.alg || _.len != other.len) return false;
        const eq = fixedTimeEq(_.buf[0.._.len], other.buf[0..other.len]);
        return eq;
    }

    /// Formats the digest as lowercase hex into `dst` (respecting `displayBackward()`).
    pub fn toHexBuf(dst: []u8): HashError![]const u8 {
        if (dst.len < _.len * 2) return HashError.InvalidLength;
        if (_.alg.displayBackward()) {
            let rev: [64]u8 = undefined;
            for (i of 0.._.len) {
                rev[i] = _.buf[_.len - 1 - i];
            }
            return encodeHexLower(rev[0.._.len], dst);
        }
        return encodeHexLower(_.buf[0.._.len], dst);
    }

    /// Verifies that `data` hashes to `expected_hex` under `alg` in constant time.
    pub static fn verifyHex(alg: HashAlg, data: []const u8, expected_hex: []const u8): bool {
        const computed = DynamicDigest.compute(alg, data);
        let expected_bytes: [64]u8 = undefined;
        const dlen = alg.digestLen();
        if (alg.displayBackward()) {
            decodeHexReversedExact(expected_hex, expected_bytes[0..dlen]) catch return false;
        } else {
            decodeHexExact(expected_hex, expected_bytes[0..dlen]) catch return false;
        }
        return fixedTimeEq(computed.buf[0..dlen], expected_bytes[0..dlen]);
    }
}

/// Snapshot produced by `MultiHasher.finalize()`.
pub struct MultiDigest {
    pub sha256: Sha256Hash,
    pub sha256d: Sha256dHash,
    pub sha1: Sha1Hash,
    pub ripemd160: Ripemd160Hash,
    pub hash160: Hash160,
}

/// Single-pass streaming multi-hasher that simultaneously computes SHA-256, SHA-256d,
/// SHA-1, RIPEMD-160, and Bitcoin HASH160 over a single stream of bytes.
pub struct MultiHasher {
    sha256_eng: Sha256Engine,
    sha1_eng: Sha1Engine,
    rmd_eng: Ripemd160Engine,

    pub static fn init(): MultiHasher {
        return MultiHasher{
            .sha256_eng = Sha256Engine.init(),
            .sha1_eng = Sha1Engine.init(),
            .rmd_eng = Ripemd160Engine.init(),
        };
    }

    pub fn input(*_, data: []const u8) {
        _.sha256_eng.input(data);
        _.sha1_eng.input(data);
        _.rmd_eng.input(data);
    }

    pub fn nBytesHashed(): u64 {
        return _.sha256_eng.nBytesHashed();
    }

    pub fn finalize(): MultiDigest {
        const s256 = _.sha256_eng.finalize();
        const s256d = Sha256dHash.fromByteArray(Sha256Hash.hash(&s256.bytes).bytes);
        const s1 = _.sha1_eng.finalize();
        const rmd = _.rmd_eng.finalize();
        const h160 = Hash160.fromByteArray(Ripemd160Hash.hash(&s256.bytes).bytes);
        return MultiDigest{
            .sha256 = s256,
            .sha256d = s256d,
            .sha1 = s1,
            .ripemd160 = rmd,
            .hash160 = h160,
        };
    }

    pub fn reset(*_) {
        _.sha256_eng.reset();
        _.sha1_eng.reset();
        _.rmd_eng.reset();
    }
}

/// Decoded Bitcoin `CompactSize` variable-length unsigned integer + byte width consumed.
pub struct CompactSizeDecoded {
    pub value: u64,
    pub bytes_read: usize,
}

/// Encodes `value` into Bitcoin's `CompactSize` wire format (`1`, `3`, `5`, or `9` bytes).
pub fn encodeCompactSize(value: u64, dst: []u8): HashError![]const u8 {
    if (value < 0xfd) {
        if (dst.len < 1) return HashError.InvalidLength;
        dst[0] = @intCast(value);
        return dst[0..1];
    } else if (value <= 0xffff) {
        if (dst.len < 3) return HashError.InvalidLength;
        dst[0] = 0xfd;
        dst[1] = @intCast(value & 0xff);
        dst[2] = @intCast((value >> 8) & 0xff);
        return dst[0..3];
    } else if (value <= 0xffffffff) {
        if (dst.len < 5) return HashError.InvalidLength;
        dst[0] = 0xfe;
        dst[1] = @intCast(value & 0xff);
        dst[2] = @intCast((value >> 8) & 0xff);
        dst[3] = @intCast((value >> 16) & 0xff);
        dst[4] = @intCast((value >> 24) & 0xff);
        return dst[0..5];
    } else {
        if (dst.len < 9) return HashError.InvalidLength;
        dst[0] = 0xff;
        dst[1] = @intCast(value & 0xff);
        dst[2] = @intCast((value >> 8) & 0xff);
        dst[3] = @intCast((value >> 16) & 0xff);
        dst[4] = @intCast((value >> 24) & 0xff);
        dst[5] = @intCast((value >> 32) & 0xff);
        dst[6] = @intCast((value >> 40) & 0xff);
        dst[7] = @intCast((value >> 48) & 0xff);
        dst[8] = @intCast((value >> 56) & 0xff);
        return dst[0..9];
    }
}

/// Decodes a Bitcoin `CompactSize` varint from `src`, rejecting non-canonical encodings.
pub fn decodeCompactSize(src: []const u8): HashError!CompactSizeDecoded {
    if (src.len == 0) return HashError.InvalidLength;
    const tag = src[0];
    if (tag < 0xfd) {
        return CompactSizeDecoded{ .value = tag, .bytes_read = 1 };
    } else if (tag == 0xfd) {
        if (src.len < 3) return HashError.InvalidLength;
        const v: u64 = @as(u64, src[1]) | (@as(u64, src[2]) << 8);
        if (v < 0xfd) return HashError.InvalidHexChar;
        return CompactSizeDecoded{ .value = v, .bytes_read = 3 };
    } else if (tag == 0xfe) {
        if (src.len < 5) return HashError.InvalidLength;
        const v: u64 = @as(u64, src[1])
            | (@as(u64, src[2]) << 8)
            | (@as(u64, src[3]) << 16)
            | (@as(u64, src[4]) << 24);
        if (v <= 0xffff) return HashError.InvalidHexChar;
        return CompactSizeDecoded{ .value = v, .bytes_read = 5 };
    } else {
        if (src.len < 9) return HashError.InvalidLength;
        const v: u64 = @as(u64, src[1])
            | (@as(u64, src[2]) << 8)
            | (@as(u64, src[3]) << 16)
            | (@as(u64, src[4]) << 24)
            | (@as(u64, src[5]) << 32)
            | (@as(u64, src[6]) << 40)
            | (@as(u64, src[7]) << 48)
            | (@as(u64, src[8]) << 56);
        if (v <= 0xffffffff) return HashError.InvalidHexChar;
        return CompactSizeDecoded{ .value = v, .bytes_read = 9 };
    }
}

/// Computes an iterative SHA-256 hash chain (`H^rounds(seed)`), used in hash-chain
/// commitments and Lightning Network shachain derivations.
pub fn sha256Chain(seed: []const u8, rounds: usize): Sha256Hash {
    let cur = Sha256Hash.hash(seed);
    if (rounds <= 1) return cur;
    for (i of 1..rounds) {
        * = i;
        cur = Sha256Hash.hash(&cur.bytes);
    }
    return cur;
}
