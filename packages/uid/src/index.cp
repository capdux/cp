// Source: npm/uid@2.0.2 (https://github.com/lukeed/uid, MIT) | Upstream LOC: 39 -> CP LOC: 225 (576.9%)
const std = @import("std");

/// Default ID length when `len` is omitted or 0 (matches JS `len || 11`).
pub const DEFAULT_LENGTH: u64 = 11;

/// Buffer size in bytes for the default hex-buffered `uid` mode (512 hex chars).
pub const DEFAULT_BUFFER_SIZE: u64 = 256;

/// Buffer size in bytes for the `uid/secure` CSPRNG mode (4096 bytes).
pub const SECURE_BUFFER_SIZE: u64 = 256 * 16;

/// Hex digit table for byte-to-hex conversion.
const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Base36 alphabet matching upstream `uid/single`:
/// `var IDX = 36, HEX = ''; while (IDX--) HEX += IDX.toString(36);`
pub const SINGLE_ALPHABET: []const u8 = "zyxwvutsrqponmlkjihgfedcba9876543210";

/// Return the 2-character lowercase hexadecimal string for byte `b` (`"00"` .. `"ff"`).
pub fn byteToHex(b: u8): [2]u8 {
    return [
        HEX_DIGITS[@as(usize, @intCast(b >> 4))],
        HEX_DIGITS[@as(usize, @intCast(b & 0x0f))],
    ];
}

/// Default buffered `uid` generator (mirrors `uid/dist/index.mjs`).
/// Maintains a 512-character hex buffer filled from a fast PRNG and slices
/// substrings of the requested length, refilling when `idx + tmp > SIZE * 2`.
pub struct UidGenerator {
    pub prng: std.Random.DefaultPrng,
    pub buffer: [512]u8,
    pub initialized: bool,
    pub idx: u64,

    /// Create a new `UidGenerator` seeded with the given 64-bit seed.
    pub static fn initWithSeed(seed: u64): UidGenerator {
        return UidGenerator {
            prng: std.Random.DefaultPrng.init(seed),
            buffer: std.mem.zeroes([512]u8),
            initialized: false,
            idx: 256,
        };
    }

    /// Create a new `UidGenerator` seeded from system cryptographic randomness.
    pub static fn init(): UidGenerator {
        let seed_bytes: [8]u8 = std.mem.zeroes([8]u8);
        std.crypto.random.bytes(&seed_bytes);
        const seed = std.mem.readInt(u64, &seed_bytes, .little);
        return UidGenerator.initWithSeed(seed);
    }

    /// Refill the internal 512-character hex buffer.
    fn refill(*_) {
        let rng = _.prng.random();
        let i: u64 = 0;
        while (i < DEFAULT_BUFFER_SIZE) {
            const b = rng.int(u8);
            const h = byteToHex(b);
            _.buffer[@as(usize, @intCast(i * 2))] = h[0];
            _.buffer[@as(usize, @intCast(i * 2 + 1))] = h[1];
            i += 1;
        }
        _.idx = 0;
        _.initialized = true;
    }

    /// Generate a unique hex ID of length `len` (defaults to 11 when `len == 0`).
    /// For lengths larger than 512, fills output directly from the PRNG.
    pub fn next(*_, alloc: std.mem.Allocator, len: u64): ![]u8 {
        const tmp: u64 = if (len == 0) DEFAULT_LENGTH else len;
        let out = try alloc.alloc(u8, @as(usize, @intCast(tmp)));

        if (tmp > DEFAULT_BUFFER_SIZE * 2) {
            let rng = _.prng.random();
            let pos: u64 = 0;
            while (pos < tmp) {
                const h = byteToHex(rng.int(u8));
                out[@as(usize, @intCast(pos))] = h[0];
                if (pos + 1 < tmp) {
                    out[@as(usize, @intCast(pos + 1))] = h[1];
                }
                pos += 2;
            }
            return out;
        }

        if (!_.initialized || (_.idx + tmp) > DEFAULT_BUFFER_SIZE * 2) {
            _.refill();
        }

        const start = @as(usize, @intCast(_.idx));
        const end = @as(usize, @intCast(_.idx + tmp));
        @memcpy(out, _.buffer[start..end]);
        _.idx += 1;
        return out;
    }
}

/// Cryptographically secure buffered `uid/secure` generator (mirrors `uid/secure/index.mjs`).
/// Maintains a 4096-byte buffer filled via `std.crypto.random.bytes`.
pub struct SecureUidGenerator {
    pub buffer: [4096]u8,
    pub initialized: bool,
    pub idx: u64,

    /// Create a new `SecureUidGenerator`.
    pub static fn init(): SecureUidGenerator {
        return SecureUidGenerator {
            buffer: std.mem.zeroes([4096]u8),
            initialized: false,
            idx: 256,
        };
    }

    /// Generate a cryptographically secure hex ID of length `len` (defaults to 11 when `len == 0`).
    pub fn next(*_, alloc: std.mem.Allocator, len: u64): ![]u8 {
        const tmp: u64 = if (len == 0) DEFAULT_LENGTH else len;
        const num: u64 = (1 + tmp) / 2;
        let out = try alloc.alloc(u8, @as(usize, @intCast(tmp)));

        if (num > SECURE_BUFFER_SIZE) {
            let pos: u64 = 0;
            let raw: [64]u8 = std.mem.zeroes([64]u8);
            while (pos < tmp) {
                std.crypto.random.bytes(&raw);
                let j: u64 = 0;
                while (j < 64 && pos < tmp) {
                    const h = byteToHex(raw[@as(usize, @intCast(j))]);
                    out[@as(usize, @intCast(pos))] = h[0];
                    pos += 1;
                    if (pos < tmp) {
                        out[@as(usize, @intCast(pos))] = h[1];
                        pos += 1;
                    }
                    j += 1;
                }
            }
            return out;
        }

        if (!_.initialized || (_.idx + num) > SECURE_BUFFER_SIZE) {
            std.crypto.random.bytes(&_.buffer);
            _.idx = 0;
            _.initialized = true;
        }

        let pos: u64 = 0;
        let rem = num;
        while (rem > 0) {
            const b = _.buffer[@as(usize, @intCast(_.idx))];
            _.idx += 1;
            const h = byteToHex(b);
            if (pos < tmp) {
                out[@as(usize, @intCast(pos))] = h[0];
                pos += 1;
            }
            if (pos < tmp) {
                out[@as(usize, @intCast(pos))] = h[1];
                pos += 1;
            }
            rem -= 1;
        }

        return out;
    }
}

/// Base36 single-use `uid/single` generator (mirrors `uid/single/index.mjs`).
/// Produces alphanumeric `[0-9a-z]` IDs without an internal byte buffer.
pub struct SingleUidGenerator {
    pub prng: std.Random.DefaultPrng,

    /// Create a new `SingleUidGenerator` with a deterministic seed.
    pub static fn initWithSeed(seed: u64): SingleUidGenerator {
        return SingleUidGenerator {
            prng: std.Random.DefaultPrng.init(seed),
        };
    }

    /// Create a new `SingleUidGenerator` seeded from system cryptographic randomness.
    pub static fn init(): SingleUidGenerator {
        let seed_bytes: [8]u8 = std.mem.zeroes([8]u8);
        std.crypto.random.bytes(&seed_bytes);
        const seed = std.mem.readInt(u64, &seed_bytes, .little);
        return SingleUidGenerator.initWithSeed(seed);
    }

    /// Generate a base36 ID of length `len` (defaults to 11 when `len == 0`).
    pub fn next(*_, alloc: std.mem.Allocator, len: u64): ![]u8 {
        const num: u64 = if (len == 0) DEFAULT_LENGTH else len;
        let out = try alloc.alloc(u8, @as(usize, @intCast(num)));
        let rng = _.prng.random();
        let i: u64 = 0;
        while (i < num) {
            const pick = rng.intRangeLessThan(usize, 0, 36);
            out[@as(usize, @intCast(i))] = SINGLE_ALPHABET[pick];
            i += 1;
        }
        return out;
    }
}

/// Generate a random hex ID of length `len` (defaults to 11 if `len == 0`).
/// Equivalent to `import { uid } from "uid"`.
pub fn uid(alloc: std.mem.Allocator, len: u64): ![]u8 {
    let gen = UidGenerator.init();
    return try gen.next(alloc, len);
}

/// Generate a cryptographically secure random hex ID of length `len` (defaults to 11 if `len == 0`).
/// Equivalent to `import { uid } from "uid/secure"`.
pub fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8 {
    let gen = SecureUidGenerator.init();
    return try gen.next(alloc, len);
}

/// Generate a random base36 (`[0-9a-z]`) ID of length `len` (defaults to 11 if `len == 0`).
/// Equivalent to `import { uid } from "uid/single"`.
pub fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8 {
    let gen = SingleUidGenerator.init();
    return try gen.next(alloc, len);
}
