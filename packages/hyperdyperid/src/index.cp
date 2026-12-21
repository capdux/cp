// Source: npm/hyperdyperid@1.2.0 (https://github.com/streamich/hyperdyperid, MIT) | Upstream LOC: 171 -> CP LOC: 182 (106.4%)
const std = @import("std");
import { fillRandom } from "cap:crypto";

pub const BASE36_CHARS: []const u8 = "0123456789abcdefghijklmnopqrstuvwxyz";
pub const DEFAULT_ALPHABET: []const u8 = "abcdefghijklmnopqrstuvwxyz0123456789";
pub const HYPERID_ALPHABET: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

fn seedNonZeroU32(): u32 {
    let raw: [4]u8 = [0, 0, 0, 0];
    fillRandom(&raw);
    const v: u32 = (raw[0] as u32) | ((raw[1] as u32) << 8) | ((raw[2] as u32) << 16) | ((raw[3] as u32) << 24);
    return if (v == 0) 0x9e3779b9 else v;
}

/// Base-36 1-char lookup (0..35), parity with `maps.map1`.
pub fn map1(n: u32): u8 {
    return BASE36_CHARS[n % 36];
}

/// Base-36 2-char lookup (0..1295), parity with `maps.map2`.
pub fn map2(n: u32): [2]u8 {
    const v = n % 1296;
    return [BASE36_CHARS[v / 36], BASE36_CHARS[v % 36]];
}

/// Base-36 3-char lookup (0..46655), parity with `maps.map3`.
pub fn map3(n: u32): [3]u8 {
    const v = n % 46656;
    return [BASE36_CHARS[v / 1296], BASE36_CHARS[(v / 36) % 36], BASE36_CHARS[v % 36]];
}

/// 32-bit Xorshift PRNG (parity with `xorshift32.js` and `randomU32.js`).
pub struct Xorshift32 {
    pub state: u32,

    pub static fn init(): Xorshift32 {
        return Xorshift32 { state: seedNonZeroU32() };
    }

    pub static fn initSeed(seed: u32): Xorshift32 {
        return Xorshift32 { state: if (seed == 0) 1 else seed };
    }

    /// Signed 32-bit xorshift step (`x ^= x << 13; x ^= x >> 17; x ^= x << 5`).
    pub fn nextSigned(*_): i32 {
        let x: i32 = @bitCast(_.state);
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        _.state = @bitCast(x);
        return x;
    }

    /// Unsigned 32-bit xorshift step (`x ^= x << 13; x ^= x >>> 17; x ^= x << 5`).
    pub fn nextUnsigned(*_): u32 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        _.state = x;
        return x;
    }

    /// Generate a random 32-bit unsigned integer in `[min, max]`.
    pub fn nextInRange(*_, min: u32, max: u32): u32 {
        const val = _.nextUnsigned();
        if (max <= min) return min;
        const span: u64 = (max as u64) - (min as u64) + 1;
        return ((val as u64) % span) as u32 + min;
    }
}

let default_xorshift: Xorshift32 = Xorshift32 { state: 0x12345678 };
let default_rand_u32: Xorshift32 = Xorshift32 { state: 0x87654321 };
let default_str3_gen: Str3Gen = Str3Gen { rng: Xorshift32 { state: 0x13579bdf } };
let default_str5_gen: Str5Gen = Str5Gen { rng: Xorshift32 { state: 0x2468ace1 } };
let default_str6_gen: Str6Gen = Str6Gen { rng: Xorshift32 { state: 0x369cf258 } };
let default_str10_gen: Str10Gen = Str10Gen {
    gen1: Str5Gen { rng: Xorshift32 { state: 0x51a2b3c4 } },
    gen2: Str5Gen { rng: Xorshift32 { state: 0x7d8e9fa1 } },
};

pub fn makexorshift32(): Xorshift32 { return Xorshift32.init(); }
pub fn xorshift32(): i32 { return default_xorshift.nextSigned(); }
pub fn randomU32(min: u32, max: u32): u32 { return default_rand_u32.nextInRange(min, max); }

/// Fill `out` with random characters drawn from `alphabet` (defaults to lowercase alphanumeric).
pub fn strInto(out: []u8, alphabet: ([]const u8)?): []u8 {
    const alpha = alphabet orelse DEFAULT_ALPHABET;
    if (alpha.len == 0) return out[0..0];
    let rng = Xorshift32.init();
    for (i of 0..out.len) {
        out[i] = alpha[(rng.nextUnsigned() as usize) % alpha.len];
    }
    return out;
}

/// Allocate and return a random string of `length` from `alphabet`.
pub fn str(allocator: std.mem.Allocator, length: usize, alphabet: ([]const u8)?): ![]u8 {
    const buf = try unsafe { allocator.alloc(u8, length) };
    * = strInto(buf, alphabet);
    return buf;
}

/// Generator for 3-char base-36 random strings (parity with `str3_36.js`).
pub struct Str3Gen {
    rng: Xorshift32,
    pub static fn init(): Str3Gen { return Str3Gen { rng: Xorshift32.init() }; }
    pub fn next(*_): [3]u8 {
        const s: u32 = @bitCast(_.rng.nextSigned());
        return map3((s >> 1) % 46656);
    }
}

/// Generator for 5-char base-36 random strings (parity with `str5_36.js`).
pub struct Str5Gen {
    rng: Xorshift32,
    pub static fn init(): Str5Gen { return Str5Gen { rng: Xorshift32.init() }; }
    pub fn next(*_): [5]u8 {
        const s: u32 = @bitCast(_.rng.nextSigned());
        const val = s >> 1;
        const a = map3(val % 46656);
        const b = map2((val >> 18) % 1296);
        return [a[0], a[1], a[2], b[0], b[1]];
    }
}

/// Generator for 6-char base-36 random strings (parity with `str6_36.js`).
pub struct Str6Gen {
    rng: Xorshift32,
    pub static fn init(): Str6Gen { return Str6Gen { rng: Xorshift32.init() }; }
    pub fn next(*_): [6]u8 {
        const s: u32 = @bitCast(_.rng.nextSigned());
        const val = s >> 1;
        const a = map3(val % 46656);
        const b = map3((val >> 16) % 46656);
        return [a[0], a[1], a[2], b[0], b[1], b[2]];
    }
}

/// Generator for 10-char base-36 random strings (parity with `str10_36.js`).
pub struct Str10Gen {
    gen1: Str5Gen,
    gen2: Str5Gen,
    pub static fn init(): Str10Gen { return Str10Gen { gen1: Str5Gen.init(), gen2: Str5Gen.init() }; }
    pub fn next(*_): [10]u8 {
        const a = _.gen1.next();
        const b = _.gen2.next();
        return [a[0], a[1], a[2], a[3], a[4], b[0], b[1], b[2], b[3], b[4]];
    }
}

pub fn makestr3_36(): Str3Gen { return Str3Gen.init(); }
pub fn makestr5_36(): Str5Gen { return Str5Gen.init(); }
pub fn makestr6_36(): Str6Gen { return Str6Gen.init(); }
pub fn makestr10_36(): Str10Gen { return Str10Gen.init(); }
pub fn str3_36(): [3]u8 { return default_str3_gen.next(); }
pub fn str5_36(): [5]u8 { return default_str5_gen.next(); }
pub fn str6_36(): [6]u8 { return default_str6_gen.next(); }
pub fn str10_36(): [10]u8 { return default_str10_gen.next(); }

/// HyperID generator producing `<22-char-random-prefix>/<counter>` IDs (parity with `hyperid.js`).
pub struct HyperId {
    pub prefix: [23]u8,
    pub count: u64,

    pub static fn init(): HyperId {
        let p: [23]u8 = undefined;
        * = strInto(p[0..22], HYPERID_ALPHABET);
        p[22] = '/';
        return HyperId { prefix: p, count: 0 };
    }

    pub fn next(*_, allocator: std.mem.Allocator): ![]u8 {
        const c = _.count;
        _.count += 1;
        return try std.fmt.allocPrint(allocator, "{s}{d}", .{ _.prefix[0..23], c });
    }
}

pub fn hyperid(): HyperId { return HyperId.init(); }
