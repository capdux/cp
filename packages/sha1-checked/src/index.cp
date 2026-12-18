// Source: crates.io/sha1-checked@0.10.0 (https://github.com/RustCrypto/hashes, MIT OR Apache-2.0) | Upstream LOC: 2331 -> CP LOC: 1907 (81.8%)
// Collision-checked SHA-1 based on Marc Stevens' sha1collisiondetection (SHA-1DC).
// Detects known SHA-1 cryptanalytic collision attacks (including SHAttered) and
// optionally applies safe-hash mitigation (two extra compression rounds).
const std = @import("std");
import * as compress_mod from "./compress.cp";
import * as ubc_mod from "./ubc_check.cp";

pub const BLOCK_SIZE: usize = compress_mod.BLOCK_SIZE;
pub const OUTPUT_SIZE: usize = 20;
const STATE_LEN: usize = 5;
const INITIAL_H: [STATE_LEN]u32 = [0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0];

pub const DetectionState = compress_mod.DetectionState;
pub const ubcCheck = ubc_mod.ubcCheck;
pub const SHA1_DVS = ubc_mod.SHA1_DVS;

/// 20-byte SHA-1 digest output.
pub const Output = [OUTPUT_SIZE]u8;

/// Result when finalizing a collision-checked SHA-1 hash.
pub const CollisionResult = union(enum) {
    /// No collision was detected; contains the standard SHA-1 digest.
    ok: Output,
    /// A collision attack was detected and mitigated via safe-hash recompression.
    mitigated: Output,
    /// A collision attack was detected; safe_hash was disabled so the raw colliding hash is returned.
    collision: Output,

    /// Returns a copy of the 20-byte output digest.
    pub fn hash(): Output {
        return switch (_) {
            .ok => |h| h,
            .mitigated => |h| h,
            .collision => |h| h,
        };
    }

    /// Returns `true` if a collision was detected (either `.mitigated` or `.collision`).
    pub fn hasCollision(): bool {
        return switch (_) {
            .ok => false,
            .mitigated, .collision => true,
        };
    }

    /// Returns `true` if the digest was mitigated via safe-hash.
    pub fn isMitigated(): bool {
        return switch (_) {
            .mitigated => true,
            else => false,
        };
    }
};

/// Builder for configuring `Sha1` collision detection options.
pub struct Builder {
    pub detect_collision: bool = true,
    pub safe_hash: bool = true,
    pub ubc_check: bool = true,
    pub reduced_round_collision: bool = false,

    /// Returns a `Builder` with default settings (detect=true, safe_hash=true, ubc=true, reduced=false).
    pub static fn default(): Builder {
        return Builder {};
    }

    /// Enable or disable collision detection entirely. Default: `true`.
    pub fn detectCollision(detect: bool): Builder {
        return Builder {
            detect_collision: detect,
            safe_hash: _.safe_hash,
            ubc_check: _.ubc_check,
            reduced_round_collision: _.reduced_round_collision,
        };
    }

    /// Enable or disable automatic safe-hash mitigation when a collision is found. Default: `true`.
    pub fn safeHash(enable: bool): Builder {
        return Builder {
            detect_collision: _.detect_collision,
            safe_hash: enable,
            ubc_check: _.ubc_check,
            reduced_round_collision: _.reduced_round_collision,
        };
    }

    /// Enable or disable unavoidable bitconditions (UBC) pre-filtering. Default: `true`.
    pub fn useUbc(enable: bool): Builder {
        return Builder {
            detect_collision: _.detect_collision,
            safe_hash: _.safe_hash,
            ubc_check: enable,
            reduced_round_collision: _.reduced_round_collision,
        };
    }

    /// Enable or disable reduced-round collision detection check. Default: `false`.
    pub fn reducedRoundCollision(enable: bool): Builder {
        return Builder {
            detect_collision: _.detect_collision,
            safe_hash: _.safe_hash,
            ubc_check: _.ubc_check,
            reduced_round_collision: enable,
        };
    }

    fn intoDetectionState(): (DetectionState)? {
        if (_.detect_collision) {
            return DetectionState {
                safe_hash: _.safe_hash,
                ubc_check: _.ubc_check,
                reduced_round_collision: _.reduced_round_collision,
            };
        }
        return null;
    }

    /// Build a configured `Sha1` hasher instance.
    pub fn build(): Sha1 {
        return Sha1 {
            h: INITIAL_H,
            block_len: 0,
            detection: _.intoDetectionState(),
            buf: std.mem.zeroes([BLOCK_SIZE]u8),
            buf_pos: 0,
        };
    }
}

/// SHA-1 collision-detection hasher state.
pub struct Sha1 {
    h: [STATE_LEN]u32,
    block_len: u64,
    detection: (DetectionState)?,
    buf: [BLOCK_SIZE]u8,
    buf_pos: usize,

    /// Create a new `Sha1` instance with default collision detection enabled.
    pub static fn new(): Sha1 {
        return Builder.default().build();
    }

    /// Create a new `Builder` to customize collision detection settings.
    pub static fn builder(): Builder {
        return Builder.default();
    }

    /// Oneshot hashing of `data`, returning a `CollisionResult`.
    pub static fn tryDigest(data: []const u8): CollisionResult {
        let hasher = Sha1.new();
        hasher.update(data);
        return hasher.tryFinalize();
    }

    /// Oneshot hashing of `data`, returning the 20-byte digest directly.
    pub static fn digest(data: []const u8): Output {
        return Sha1.tryDigest(data).hash();
    }

    /// Reset the hasher to its initial state while preserving detection configuration.
    pub fn reset(*_) {
        _.h = INITIAL_H;
        _.block_len = 0;
        _.buf_pos = 0;
        if (_.detection != null) {
            _.detection.?.reset();
        }
    }

    /// Securely zeroize internal state and buffers.
    pub fn zeroize(*_) {
        std.crypto.secureZero(u32, &_.h);
        std.crypto.secureZero(u8, &_.buf);
        _.block_len = 0;
        _.buf_pos = 0;
        if (_.detection != null) {
            _.detection.?.zeroize();
        }
    }

    /// Feed input bytes into the SHA-1 hasher.
    pub fn update(*_, input: []const u8) {
        let data = input;

        // Fill partial buffer first if non-empty.
        if (_.buf_pos > 0) {
            const need = BLOCK_SIZE - _.buf_pos;
            if (data.len < need) {
                @memcpy(_.buf[_.buf_pos .. _.buf_pos + data.len], data);
                _.buf_pos += data.len;
                return;
            }
            @memcpy(_.buf[_.buf_pos..BLOCK_SIZE], data[0..need]);
            _.compressSingleBlock(&_.buf);
            _.buf_pos = 0;
            data = data[need..];
        }

        // Process full 64-byte blocks directly from `data`.
        let offset: usize = 0;
        let blk: [BLOCK_SIZE]u8 = undefined;
        while (offset + BLOCK_SIZE <= data.len) {
            @memcpy(&blk, data[offset .. offset + BLOCK_SIZE]);
            _.compressSingleBlock(&blk);
            offset += BLOCK_SIZE;
        }

        // Buffer any remaining trailing bytes (< 64).
        const rem = data.len - offset;
        if (rem > 0) {
            @memcpy(_.buf[0..rem], data[offset..]);
            _.buf_pos = rem;
        }
    }

    fn compressSingleBlock(*_, block: *const [BLOCK_SIZE]u8) {
        _.block_len += 1;
        if (_.detection != null) {
            const slice: [1][BLOCK_SIZE]u8 = [block.*];
            compress_mod.compress(&_.h, &_.detection.?, &slice);
        } else {
            compress_mod.compressPlainBlock(&_.h, block);
        }
    }

    fn finalizeInner(*_, out: *Output) {
        const total_blocks_bytes = @as(u64, BLOCK_SIZE) * _.block_len;
        const last_block = _.buf[0.._.buf_pos];

        if (_.detection != null) {
            compress_mod.finalize(&_.h, total_blocks_bytes, last_block, &_.detection.?);
        } else {
            compress_mod.finalizePlain(&_.h, total_blocks_bytes, last_block);
        }

        for (i of 0..STATE_LEN) {
            std.mem.writeInt(u32, out[i * 4 ..][0..4], _.h[i], .big);
        }
    }

    /// Finalize the hash and report the `CollisionResult`.
    pub fn tryFinalize(*_): CollisionResult {
        let out: Output = std.mem.zeroes(Output);
        _.finalizeInner(&out);

        if (ctx := _.detection) {
            if (ctx.found_collision) {
                if (ctx.safe_hash) {
                    return CollisionResult { .mitigated = out };
                }
                return CollisionResult { .collision = out };
            }
        }
        return CollisionResult { .ok = out };
    }

    /// Finalize into `out` (consuming this hasher state).
    pub fn finalizeInto(*_, out: *Output) {
        _.finalizeInner(out);
    }

    /// Finalize into `out` and immediately reset the hasher for reuse.
    pub fn finalizeIntoReset(*_, out: *Output) {
        _.finalizeInner(out);
        _.reset();
    }

    /// Finalize and return the 20-byte digest, resetting the hasher for reuse.
    pub fn finalizeReset(*_): Output {
        let out: Output = std.mem.zeroes(Output);
        _.finalizeIntoReset(&out);
        return out;
    }

    /// Format a 20-byte digest as a 40-character lowercase hexadecimal string.
    pub static fn toHex(digest_bytes: Output): [40]u8 {
        const alphabet = "0123456789abcdef";
        let hex: [40]u8 = undefined;
        for (i of 0..OUTPUT_SIZE) {
            const b = digest_bytes[i];
            hex[i * 2] = alphabet[b >> 4];
            hex[i * 2 + 1] = alphabet[b & 0x0f];
        }
        return hex;
    }
}
