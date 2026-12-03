// Source: crates.io/siphasher (https://github.com/jedisct1/rust-siphash)
/// `@cap/siphasher` — 1:1 CP parity port of Rust `siphasher` (v1.0.2).
///
/// Implements keyed streaming SipHash-2-4, SipHash-1-3, SipHash128-2-4, and
/// SipHash128-1-3 hashers with zero heap allocation, 2-lane `@Vector(2, u64)`
/// ARX SIMD rounds, `@memcpy` tail buffering, and unrolled 32-byte block
/// ingestion.
///
/// See: <https://www.aumasson.jp/siphash/siphash.pdf>
///
/// Although the SipHash algorithm is considered to be generally strong,
/// it is not intended for cryptographic purposes. As such, all
/// cryptographic uses of this implementation are _strongly discouraged_.

const FEATURE_STD: bool = true;
const FEATURE_SERDE: bool = true;

/// Indicates whether the standard library compatibility layer is active.
@cfg(feature = "std")
pub const SIPHASHER_STD_ENABLED: bool = true;

/// Indicates `no_std` mode when `std` feature is disabled.
@cfg(not(feature = "std"))
pub const SIPHASHER_NO_STD: bool = true;

/// Indicates whether `serde` state/digest serialization helpers are enabled.
@cfg(feature = "serde")
pub const SIPHASHER_SERDE_ENABLED: bool = true;

type SipVec2u64 = @Vector(2, u64);
type SipVec2u6 = @Vector(2, u6);

/// Initial SipHash constant `v0` (`"somepseu"` in ASCII).
pub const SIP_C0: u64 = ((0x736f6d65 as u64) << 32) | (0x70736575 as u64);
/// Initial SipHash constant `v1` (`"dorandom"` in ASCII).
pub const SIP_C1: u64 = ((0x646f7261 as u64) << 32) | (0x6e646f6d as u64);
/// Initial SipHash-128 constant `v1` (`SIP_C1 ^ 0xee` = `0x646f72616e646f83`).
pub const SIP128_C1: u64 = ((0x646f7261 as u64) << 32) | (0x6e646f83 as u64);
/// Initial SipHash constant `v2` (`"lygenera"` in ASCII).
pub const SIP_C2: u64 = ((0x6c796765 as u64) << 32) | (0x6e657261 as u64);
/// Initial SipHash constant `v3` (`"tedbytes"` in ASCII).
pub const SIP_C3: u64 = ((0x74656462 as u64) << 32) | (0x79746573 as u64);

// ---------------------------------------------------------------------------
// Key & Internal State Types
// ---------------------------------------------------------------------------

/// A 128-bit SipHash key represented as a pair of 64-bit little-endian halves.
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct SipKey {
    /// First 64-bit key half (`k0`).
    pub k0: u64,
    /// Second 64-bit key half (`k1`).
    pub k1: u64,

    /// Constructs a `SipKey` from two 64-bit key halves.
    pub static fn new(k0: u64, k1: u64) -> SipKey {
        return SipKey{ k0: k0, k1: k1 };
    }

    /// Constructs a `SipKey` from a 16-byte little-endian key array.
    pub static fn fromBytes(key: [16]u8) -> SipKey {
        return SipKey{
            k0: loadU64Le(key[0..16], 0 as usize),
            k1: loadU64Le(key[0..16], 8 as usize),
        };
    }

    /// Serializes the key into a 16-byte little-endian array.
    pub fn toBytes() -> [16]u8 {
        let out: [16]u8 = [0; 16];
        storeU64Le(out[0..16], 0 as usize, _.k0);
        storeU64Le(out[0..16], 8 as usize, _.k1);
        return out;
    }
}

/// Internal 256-bit ARX state `(v0, v1, v2, v3)` of a SipHash instance.
///
/// Mirrors `sip::State` and `sip128::State` in Rust `siphasher`.
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct SipState {
    /// State lane 0.
    pub v0: u64,
    /// State lane 1.
    pub v1: u64,
    /// State lane 2.
    pub v2: u64,
    /// State lane 3.
    pub v3: u64,

    /// Creates a zero-initialized `SipState`.
    pub static fn zero() -> SipState {
        return SipState{ v0: 0, v1: 0, v2: 0, v3: 0 };
    }

    /// Initializes a 64-bit SipHash state from key halves `(k0, k1)`.
    pub static fn init64(k0: u64, k1: u64) -> SipState {
        return SipState{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
        };
    }

    /// Initializes a 128-bit SipHash state from key halves `(k0, k1)`.
    ///
    /// Note that `v1` is XORed with `0xee` per the SipHash-128 specification.
    pub static fn init128(k0: u64, k1: u64) -> SipState {
        return SipState{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP128_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
        };
    }

    /// Returns the XOR fold of all four state lanes (`v0 ^ v1 ^ v2 ^ v3`).
    pub fn xorFold() -> u64 {
        return _.v0 ^ _.v1 ^ _.v2 ^ _.v3;
    }
}

// ---------------------------------------------------------------------------
// Migrated Rust Macros (`compress!`, `load_int_le!`, `u8to64_le!`)
// & 2-Lane SIMD ARX SipRound Primitives
// ---------------------------------------------------------------------------

/// Rotates a 64-bit unsigned integer left by `n` bits (`u64::rotate_left`).
pub fn rotl64(x: u64, n: u6) -> u64 {
    if (n == 0) {
        return x;
    }
    const r: u6 = (64 as u7 - (n as u7)) as u6;
    return (x << n) | (x >> r);
}

/// 2-lane `@Vector(2, u64)` SIMD ARX SipRound compression step.
///
/// Computes one full SipRound over `(v0, v1, v2, v3)` using parallel vector lanes.
pub fn sipRound(s: SipState) -> SipState {
    // Lane 0: (v0, v1), Lane 1: (v2, v3)
    const v_even_0: SipVec2u64 = [s.v0, s.v2];
    const v_odd_0: SipVec2u64 = [s.v1, s.v3];
    const sum_a: SipVec2u64 = v_even_0 +% v_odd_0;
    const shl_a: SipVec2u6 = [13 as u6, 16 as u6];
    const shr_a: SipVec2u6 = [51 as u6, 48 as u6];
    const rot_a: SipVec2u64 = (v_odd_0 << shl_a) | (v_odd_0 >> shr_a);
    const xor_a: SipVec2u64 = rot_a ^ sum_a;
    const even_a: [2]u64 = sum_a;
    const odd_a: [2]u64 = xor_a;
    const v0_mid: u64 = (even_a[0] << 32) | (even_a[0] >> 32);
    const v2_mid: u64 = even_a[1];

    // Cross-lane half-round: (v0_mid + v3, v2_mid + v1)
    const v_even_1: SipVec2u64 = [v0_mid, v2_mid];
    const v_odd_1: SipVec2u64 = [odd_a[1], odd_a[0]];
    const sum_b: SipVec2u64 = v_even_1 +% v_odd_1;
    const shl_b: SipVec2u6 = [21 as u6, 17 as u6];
    const shr_b: SipVec2u6 = [43 as u6, 47 as u6];
    const rot_b: SipVec2u64 = (v_odd_1 << shl_b) | (v_odd_1 >> shr_b);
    const xor_b: SipVec2u64 = rot_b ^ sum_b;
    const even_b: [2]u64 = sum_b;
    const odd_b: [2]u64 = xor_b;
    const v2_out: u64 = (even_b[1] << 32) | (even_b[1] >> 32);

    return SipState{
        v0: even_b[0],
        v1: odd_b[1],
        v2: v2_out,
        v3: odd_b[0],
    };
}

/// Scalar in-place SipHash compression round.
///
/// Direct CP migration of Rust `macro_rules! compress!($state:expr)` from `common.rs`.
pub fn sipCompressState(state: *SipState) {
    let v0 = state.v0;
    let v1 = state.v1;
    let v2 = state.v2;
    let v3 = state.v3;
    v0 = v0 +% v1;
    v1 = rotl64(v1, 13 as u6);
    v1 ^= v0;
    v0 = rotl64(v0, 32 as u6);
    v2 = v2 +% v3;
    v3 = rotl64(v3, 16 as u6);
    v3 ^= v2;
    v0 = v0 +% v3;
    v3 = rotl64(v3, 21 as u6);
    v3 ^= v0;
    v2 = v2 +% v1;
    v1 = rotl64(v1, 17 as u6);
    v1 ^= v2;
    v2 = rotl64(v2, 32 as u6);
    state.v0 = v0;
    state.v1 = v1;
    state.v2 = v2;
    state.v3 = v3;
}

/// Scalar functional SipHash compression round on 4 explicit lanes.
///
/// Direct CP migration of Rust `macro_rules! compress!($v0, $v1, $v2, $v3)` from `common.rs`.
pub fn sipCompress4(v0_in: u64, v1_in: u64, v2_in: u64, v3_in: u64) -> SipState {
    let s = SipState{ v0: v0_in, v1: v1_in, v2: v2_in, v3: v3_in };
    sipCompressState(&s);
    return s;
}

/// Loads a 16-bit unsigned integer from `buf` at `offset` in little-endian order.
///
/// Direct CP migration of Rust `macro_rules! load_int_le!($buf, $i, u16)` from `common.rs`.
pub fn loadU16Le(buf: []const u8, offset: usize) -> u16 {
    return (buf[offset] as u16)
        | ((buf[offset + 1] as u16) << 8);
}

/// Loads a 32-bit unsigned integer from `buf` at `offset` in little-endian order.
///
/// Direct CP migration of Rust `macro_rules! load_int_le!($buf, $i, u32)` from `common.rs`.
pub fn loadU32Le(buf: []const u8, offset: usize) -> u32 {
    return (buf[offset] as u32)
        | ((buf[offset + 1] as u32) << 8)
        | ((buf[offset + 2] as u32) << 16)
        | ((buf[offset + 3] as u32) << 24);
}

/// Loads a 64-bit unsigned integer from `buf` at `offset` in little-endian order.
///
/// Direct CP migration of Rust `macro_rules! load_int_le!($buf, $i, u64)` from `common.rs`.
pub fn loadU64Le(buf: []const u8, offset: usize) -> u64 {
    return (buf[offset] as u64)
        | ((buf[offset + 1] as u64) << 8)
        | ((buf[offset + 2] as u64) << 16)
        | ((buf[offset + 3] as u64) << 24)
        | ((buf[offset + 4] as u64) << 32)
        | ((buf[offset + 5] as u64) << 40)
        | ((buf[offset + 6] as u64) << 48)
        | ((buf[offset + 7] as u64) << 56);
}

/// Internal alias retained for compatibility with existing SIMD block paths.
fn loadLe64(buf: []const u8, offset: usize) -> u64 {
    return loadU64Le(buf, offset);
}

/// Stores a 64-bit unsigned integer into `buf` at `offset` in little-endian order.
pub fn storeU64Le(buf: []u8, offset: usize, val: u64) {
    buf[offset] = (val & 0xFF) as u8;
    buf[offset + 1] = ((val >> 8) & 0xFF) as u8;
    buf[offset + 2] = ((val >> 16) & 0xFF) as u8;
    buf[offset + 3] = ((val >> 24) & 0xFF) as u8;
    buf[offset + 4] = ((val >> 32) & 0xFF) as u8;
    buf[offset + 5] = ((val >> 40) & 0xFF) as u8;
    buf[offset + 6] = ((val >> 48) & 0xFF) as u8;
    buf[offset + 7] = ((val >> 56) & 0xFF) as u8;
}

/// Loads a `u64` using up to 7 bytes (`len < 8`) from `buf` starting at `start` in LE order.
///
/// Direct CP migration of `common::u8to64_le` and `macro_rules! u8to64_le!($buf, $i, $len)`.
pub fn u8to64Le(buf: []const u8, start: usize, len: usize) -> u64 {
    let i: usize = 0;
    let out: u64 = 0;
    if (i + 3 < len) {
        out = loadU32Le(buf, start + i) as u64;
        i += 4;
    }
    if (i + 1 < len) {
        out |= (loadU16Le(buf, start + i) as u64) << ((i * 8) as u6);
        i += 2;
    }
    if (i < len) {
        out |= (buf[start + i] as u64) << ((i * 8) as u6);
    }
    return out;
}

/// Loads an 8-byte little-endian `u64` from `buf` starting at `start`.
///
/// Direct CP migration of `macro_rules! u8to64_le!($buf, $i)` from `tests.rs`.
pub fn u8to64Le8(buf: []const u8, start: usize) -> u64 {
    return loadU64Le(buf, start);
}

// ---------------------------------------------------------------------------
// SipRound Parameterization Trait (`trait Sip`) & Concrete Round Profiles
// ---------------------------------------------------------------------------

/// Trait abstracting the number of compression (`c`) and finalization (`d`) rounds.
///
/// Mirrors `trait Sip` in `sip.rs` and `sip128.rs`.
pub trait SipRounds {
    /// Executes `c` compression rounds on `state`.
    pub fn cRounds(state: *SipState);
    /// Executes `d` finalization rounds on `state`.
    pub fn dRounds(state: *SipState);
}

/// Round profile for SipHash-1-3 (`c = 1`, `d = 3`).
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct Sip13Rounds {
    /// Zero-sized marker tag for CP struct layout.
    pub _tag: u8,
}

impl SipRounds for Sip13Rounds {
    /// Executes 1 compression round (`c = 1`).
    pub fn cRounds(state: *SipState) {
        const cur = SipState{ v0: state.v0, v1: state.v1, v2: state.v2, v3: state.v3 };
        const next = sipRound(cur);
        state.v0 = next.v0;
        state.v1 = next.v1;
        state.v2 = next.v2;
        state.v3 = next.v3;
    }

    /// Executes 3 finalization rounds (`d = 3`).
    pub fn dRounds(state: *SipState) {
        let s = SipState{ v0: state.v0, v1: state.v1, v2: state.v2, v3: state.v3 };
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        state.v0 = s.v0;
        state.v1 = s.v1;
        state.v2 = s.v2;
        state.v3 = s.v3;
    }
}

/// Round profile for SipHash-2-4 (`c = 2`, `d = 4`).
@[Copy, Clone, PartialEq, Eq, Debug, Default, Hash]
pub struct Sip24Rounds {
    /// Zero-sized marker tag for CP struct layout.
    pub _tag: u8,
}

impl SipRounds for Sip24Rounds {
    /// Executes 2 compression rounds (`c = 2`).
    pub fn cRounds(state: *SipState) {
        let s = SipState{ v0: state.v0, v1: state.v1, v2: state.v2, v3: state.v3 };
        s = sipRound(s);
        s = sipRound(s);
        state.v0 = s.v0;
        state.v1 = s.v1;
        state.v2 = s.v2;
        state.v3 = s.v3;
    }

    /// Executes 4 finalization rounds (`d = 4`).
    pub fn dRounds(state: *SipState) {
        let s = SipState{ v0: state.v0, v1: state.v1, v2: state.v2, v3: state.v3 };
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        state.v0 = s.v0;
        state.v1 = s.v1;
        state.v2 = s.v2;
        state.v3 = s.v3;
    }
}

// ---------------------------------------------------------------------------
// 1. SipHash-2-4 Streaming Hasher (`sip::SipHasher24`)
// ---------------------------------------------------------------------------

/// An implementation of SipHash 2-4.
///
/// See: <https://www.aumasson.jp/siphash/siphash.pdf>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher24 {
    /// Internal state lane `v0`.
    pub v0: u64,
    /// Internal state lane `v1`.
    pub v1: u64,
    /// Internal state lane `v2`.
    pub v2: u64,
    /// Internal state lane `v3`.
    pub v3: u64,
    /// Partial 8-byte tail buffer for unaligned writes.
    pub buf: [8]u8,
    /// Number of valid bytes currently stored in `buf` (`0..8`).
    pub buf_len: usize,
    /// Total number of bytes ingested so far.
    pub total_len: u64,
    /// Original 64-bit key half `k0` (retained for `keys()` / `key()` / `reset()`).
    pub k0: u64,
    /// Original 64-bit key half `k1` (retained for `keys()` / `key()` / `reset()`).
    pub k1: u64,

    /// Initializes a `SipHasher24` keyed with `(k0, k1)`.
    pub static fn init(k0: u64, k1: u64) -> SipHasher24 {
        return SipHasher24{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
            buf: [0; 8],
            buf_len: 0,
            total_len: 0,
            k0: k0,
            k1: k1,
        };
    }

    /// Creates a new `SipHasher24` with both initial keys set to `0`.
    pub static fn new() -> SipHasher24 {
        return SipHasher24.init(0, 0);
    }

    /// Creates a `SipHasher24` that is keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher24 {
        return SipHasher24.init(key0, key1);
    }

    /// Creates a `SipHasher24` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher24 {
        const k = SipKey.fromBytes(key_bytes);
        return SipHasher24.init(k.k0, k.k1);
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return SipKey{ k0: _.k0, k1: _.k1 };
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return SipKey{ k0: _.k0, k1: _.k1 }.toBytes();
    }

    /// Resets the hasher state back to its initial keyed state.
    pub fn reset(*_) {
        _.v0 = _.k0 ^ SIP_C0;
        _.v1 = _.k1 ^ SIP_C1;
        _.v2 = _.k0 ^ SIP_C2;
        _.v3 = _.k1 ^ SIP_C3;
        _.buf = [0; 8];
        _.buf_len = 0;
        _.total_len = 0;
    }

    /// Absorbs a single 64-bit message block `m` using 2 SipRounds.
    pub fn compress(*_, m: u64) {
        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ m };
        s = sipRound(s);
        s = sipRound(s);
        _.v0 = s.v0 ^ m;
        _.v1 = s.v1;
        _.v2 = s.v2;
        _.v3 = s.v3;
    }

    /// Writes a slice of bytes into the streaming hasher.
    pub fn write(*_, data: string) {
        _.total_len += data.len as u64;
        let i: usize = 0;

        // Fill partial buffered block first
        if (_.buf_len > 0) {
            const need: usize = (8 as usize) - _.buf_len;
            const take: usize = if (data.len < need) { data.len } else { need };
            if (take > 0) {
                @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
                _.buf_len += take;
                i += take;
            }
            if (_.buf_len == 8) {
                const m = loadLe64(_.buf[0..8], 0 as usize);
                _.compress(m);
                _.buf_len = 0;
            }
        }

        // Unrolled 32-byte (4x u64) fast path
        while (i + 32 <= data.len) {
            _.compress(loadLe64(data, i));
            _.compress(loadLe64(data, i + 8));
            _.compress(loadLe64(data, i + 16));
            _.compress(loadLe64(data, i + 24));
            i += 32;
        }

        // Process remaining full 8-byte blocks directly from input
        while (i + 8 <= data.len) {
            const m = loadLe64(data, i);
            _.compress(m);
            i += 8;
        }

        // Buffer remaining tail bytes (< 8)
        const rem: usize = data.len - i;
        if (rem > 0) {
            @memcpy(_.buf[_.buf_len .. _.buf_len + rem], data[i..data.len]);
            _.buf_len += rem;
        }
    }

    /// Specialized write for a single `u8`.
    pub fn writeU8(*_, val: u8) {
        let b: [1]u8 = [val];
        _.write(b[0..1]);
    }

    /// Specialized write for a little-endian `u16`.
    pub fn writeU16(*_, val: u16) {
        let b: [2]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
        ];
        _.write(b[0..2]);
    }

    /// Specialized write for a little-endian `u32`.
    pub fn writeU32(*_, val: u32) {
        let b: [4]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 24) & 0xFF) as u8,
        ];
        _.write(b[0..4]);
    }

    /// Specialized write for a little-endian `u64`.
    pub fn writeU64(*_, val: u64) {
        let b: [8]u8 = [0; 8];
        storeU64Le(b[0..8], 0 as usize, val);
        _.write(b[0..8]);
    }

    /// Specialized write for a little-endian `u128`.
    pub fn writeU128(*_, val: u128) {
        _.writeU64((val & 0xFFFFFFFFFFFFFFFF) as u64);
        _.writeU64(((val >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    }

    /// Specialized write for a little-endian `usize`.
    pub fn writeUsize(*_, val: usize) {
        _.writeU64(val as u64);
    }

    /// Specialized write for a signed `i8`.
    pub fn writeI8(*_, val: i8) {
        _.writeU8(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i16`.
    pub fn writeI16(*_, val: i16) {
        _.writeU16(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i32`.
    pub fn writeI32(*_, val: i32) {
        _.writeU32(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i64`.
    pub fn writeI64(*_, val: i64) {
        _.writeU64(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i128`.
    pub fn writeI128(*_, val: i128) {
        _.writeU128(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `isize`.
    pub fn writeIsize(*_, val: isize) {
        _.writeI64(val as i64);
    }

    /// Writes a length prefix (`usize`) matching `core::hash::Hasher::write_length_prefix`.
    pub fn writeLengthPrefix(*_, len: usize) {
        _.writeUsize(len);
    }

    /// Writes a UTF-8 string followed by a `0xff` delimiter matching `core::hash::Hasher::write_str`.
    pub fn writeStr(*_, s: string) {
        _.write(s);
        _.writeU8(0xff as u8);
    }

    /// Finalizes and returns the 64-bit SipHash-2-4 digest without mutating internal state.
    pub fn finish() -> u64 {
        let last: u64 = (_.total_len & 0xFF) << 56;
        let k: usize = 0;
        while (k < _.buf_len) {
            last |= (_.buf[k] as u64) << ((k * 8) as u6);
            k += 1;
        }

        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ last };
        s = sipRound(s);
        s = sipRound(s);
        s.v0 ^= last;
        s.v2 ^= 0xff;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        return s.v0 ^ s.v1 ^ s.v2 ^ s.v3;
    }

    /// Hashes a byte slice in one shot using a copy of this hasher's current state.
    ///
    /// Mirrors `SipHasher24::hash(&self, bytes: &[u8]) -> u64`.
    pub fn hash(bytes: string) -> u64 {
        let copy = SipHasher24{
            v0: _.v0,
            v1: _.v1,
            v2: _.v2,
            v3: _.v3,
            buf: _.buf,
            buf_len: _.buf_len,
            total_len: _.total_len,
            k0: _.k0,
            k1: _.k1,
        };
        copy.write(bytes);
        return copy.finish();
    }
}

/// Computes SipHash-2-4 with 128-bit key `(k0, k1)` over `data`.
pub fn siphash24(k0: u64, k1: u64, data: string) -> u64 {
    let h = SipHasher24.init(k0, k1);
    h.write(data);
    return h.finish();
}

/// Computes SipHash-2-4 with a 16-byte little-endian key over `data`.
pub fn siphash24WithKey(key: [16]u8, data: string) -> u64 {
    let h = SipHasher24.newWithKey(key);
    h.write(data);
    return h.finish();
}

// ---------------------------------------------------------------------------
// 2. SipHash-1-3 Streaming Hasher (`sip::SipHasher13`)
// ---------------------------------------------------------------------------

/// An implementation of SipHash 1-3 (Rust `std::collections::HashMap` default).
///
/// See: <https://www.aumasson.jp/siphash/siphash.pdf>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher13 {
    /// Internal state lane `v0`.
    pub v0: u64,
    /// Internal state lane `v1`.
    pub v1: u64,
    /// Internal state lane `v2`.
    pub v2: u64,
    /// Internal state lane `v3`.
    pub v3: u64,
    /// Partial 8-byte tail buffer for unaligned writes.
    pub buf: [8]u8,
    /// Number of valid bytes currently stored in `buf` (`0..8`).
    pub buf_len: usize,
    /// Total number of bytes ingested so far.
    pub total_len: u64,
    /// Original 64-bit key half `k0`.
    pub k0: u64,
    /// Original 64-bit key half `k1`.
    pub k1: u64,

    /// Initializes a `SipHasher13` keyed with `(k0, k1)`.
    pub static fn init(k0: u64, k1: u64) -> SipHasher13 {
        return SipHasher13{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
            buf: [0; 8],
            buf_len: 0,
            total_len: 0,
            k0: k0,
            k1: k1,
        };
    }

    /// Creates a new `SipHasher13` with both initial keys set to `0`.
    pub static fn new() -> SipHasher13 {
        return SipHasher13.init(0, 0);
    }

    /// Creates a `SipHasher13` that is keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher13 {
        return SipHasher13.init(key0, key1);
    }

    /// Creates a `SipHasher13` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher13 {
        const k = SipKey.fromBytes(key_bytes);
        return SipHasher13.init(k.k0, k.k1);
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return SipKey{ k0: _.k0, k1: _.k1 };
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return SipKey{ k0: _.k0, k1: _.k1 }.toBytes();
    }

    /// Resets the hasher state back to its initial keyed state.
    pub fn reset(*_) {
        _.v0 = _.k0 ^ SIP_C0;
        _.v1 = _.k1 ^ SIP_C1;
        _.v2 = _.k0 ^ SIP_C2;
        _.v3 = _.k1 ^ SIP_C3;
        _.buf = [0; 8];
        _.buf_len = 0;
        _.total_len = 0;
    }

    /// Absorbs a single 64-bit message block `m` using 1 SipRound.
    pub fn compress(*_, m: u64) {
        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ m };
        s = sipRound(s);
        _.v0 = s.v0 ^ m;
        _.v1 = s.v1;
        _.v2 = s.v2;
        _.v3 = s.v3;
    }

    /// Writes a slice of bytes into the streaming hasher.
    pub fn write(*_, data: string) {
        _.total_len += data.len as u64;
        let i: usize = 0;

        if (_.buf_len > 0) {
            const need: usize = (8 as usize) - _.buf_len;
            const take: usize = if (data.len < need) { data.len } else { need };
            if (take > 0) {
                @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
                _.buf_len += take;
                i += take;
            }
            if (_.buf_len == 8) {
                const m = loadLe64(_.buf[0..8], 0 as usize);
                _.compress(m);
                _.buf_len = 0;
            }
        }

        while (i + 32 <= data.len) {
            _.compress(loadLe64(data, i));
            _.compress(loadLe64(data, i + 8));
            _.compress(loadLe64(data, i + 16));
            _.compress(loadLe64(data, i + 24));
            i += 32;
        }

        while (i + 8 <= data.len) {
            const m = loadLe64(data, i);
            _.compress(m);
            i += 8;
        }

        const rem: usize = data.len - i;
        if (rem > 0) {
            @memcpy(_.buf[_.buf_len .. _.buf_len + rem], data[i..data.len]);
            _.buf_len += rem;
        }
    }

    /// Specialized write for a single `u8`.
    pub fn writeU8(*_, val: u8) {
        let b: [1]u8 = [val];
        _.write(b[0..1]);
    }

    /// Specialized write for a little-endian `u16`.
    pub fn writeU16(*_, val: u16) {
        let b: [2]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
        ];
        _.write(b[0..2]);
    }

    /// Specialized write for a little-endian `u32`.
    pub fn writeU32(*_, val: u32) {
        let b: [4]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 24) & 0xFF) as u8,
        ];
        _.write(b[0..4]);
    }

    /// Specialized write for a little-endian `u64`.
    pub fn writeU64(*_, val: u64) {
        let b: [8]u8 = [0; 8];
        storeU64Le(b[0..8], 0 as usize, val);
        _.write(b[0..8]);
    }

    /// Specialized write for a little-endian `u128`.
    pub fn writeU128(*_, val: u128) {
        _.writeU64((val & 0xFFFFFFFFFFFFFFFF) as u64);
        _.writeU64(((val >> 64) & 0xFFFFFFFFFFFFFFFF) as u64);
    }

    /// Specialized write for a little-endian `usize`.
    pub fn writeUsize(*_, val: usize) {
        _.writeU64(val as u64);
    }

    /// Specialized write for a signed `i8`.
    pub fn writeI8(*_, val: i8) {
        _.writeU8(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i16`.
    pub fn writeI16(*_, val: i16) {
        _.writeU16(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i32`.
    pub fn writeI32(*_, val: i32) {
        _.writeU32(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i64`.
    pub fn writeI64(*_, val: i64) {
        _.writeU64(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `i128`.
    pub fn writeI128(*_, val: i128) {
        _.writeU128(@bitCast(val));
    }

    /// Specialized write for a signed little-endian `isize`.
    pub fn writeIsize(*_, val: isize) {
        _.writeI64(val as i64);
    }

    /// Writes a length prefix (`usize`) matching `core::hash::Hasher::write_length_prefix`.
    pub fn writeLengthPrefix(*_, len: usize) {
        _.writeUsize(len);
    }

    /// Writes a UTF-8 string followed by a `0xff` delimiter matching `core::hash::Hasher::write_str`.
    pub fn writeStr(*_, s: string) {
        _.write(s);
        _.writeU8(0xff as u8);
    }

    /// Finalizes and returns the 64-bit SipHash-1-3 digest without mutating internal state.
    pub fn finish() -> u64 {
        let last: u64 = (_.total_len & 0xFF) << 56;
        let k: usize = 0;
        while (k < _.buf_len) {
            last |= (_.buf[k] as u64) << ((k * 8) as u6);
            k += 1;
        }

        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ last };
        s = sipRound(s);
        s.v0 ^= last;
        s.v2 ^= 0xff;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        return s.v0 ^ s.v1 ^ s.v2 ^ s.v3;
    }

    /// Hashes a byte slice in one shot using a copy of this hasher's current state.
    ///
    /// Mirrors `SipHasher13::hash(&self, bytes: &[u8]) -> u64`.
    pub fn hash(bytes: string) -> u64 {
        let copy = SipHasher13{
            v0: _.v0,
            v1: _.v1,
            v2: _.v2,
            v3: _.v3,
            buf: _.buf,
            buf_len: _.buf_len,
            total_len: _.total_len,
            k0: _.k0,
            k1: _.k1,
        };
        copy.write(bytes);
        return copy.finish();
    }
}

/// Computes SipHash-1-3 with 128-bit key `(k0, k1)` over `data`.
pub fn siphash13(k0: u64, k1: u64, data: string) -> u64 {
    let h = SipHasher13.init(k0, k1);
    h.write(data);
    return h.finish();
}

/// Computes SipHash-1-3 with a 16-byte little-endian key over `data`.
pub fn siphash13WithKey(key: [16]u8, data: string) -> u64 {
    let h = SipHasher13.newWithKey(key);
    h.write(data);
    return h.finish();
}

// ---------------------------------------------------------------------------
// 3. Default `SipHasher` Wrapper (`sip::SipHasher(SipHasher24)`)
// ---------------------------------------------------------------------------

/// Default SipHash 2-4 wrapper matching `siphasher::sip::SipHasher`.
///
/// SipHash is a general-purpose hashing function: it runs at a good
/// speed and permits strong _keyed_ hashing.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher {
    /// Underlying `SipHasher24` instance.
    pub inner: SipHasher24,

    /// Creates a new `SipHasher` with both initial keys set to `0`.
    pub static fn new() -> SipHasher {
        return SipHasher{ inner: SipHasher24.new() };
    }

    /// Creates a `SipHasher` keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher {
        return SipHasher{ inner: SipHasher24.newWithKeys(key0, key1) };
    }

    /// Creates a `SipHasher` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher {
        return SipHasher{ inner: SipHasher24.newWithKey(key_bytes) };
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return _.inner.keys();
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return _.inner.key();
    }

    /// Resets the hasher back to its initial keyed state.
    pub fn reset(*_) {
        _.inner.reset();
    }

    /// Hashes a byte slice in one shot.
    pub fn hash(bytes: string) -> u64 {
        return _.inner.hash(bytes);
    }

    /// Writes a slice of bytes into the hasher.
    pub fn write(*_, data: string) {
        _.inner.write(data);
    }

    /// Writes a `u8` into the hasher.
    pub fn writeU8(*_, val: u8) {
        _.inner.writeU8(val);
    }

    /// Writes a `u16` into the hasher.
    pub fn writeU16(*_, val: u16) {
        _.inner.writeU16(val);
    }

    /// Writes a `u32` into the hasher.
    pub fn writeU32(*_, val: u32) {
        _.inner.writeU32(val);
    }

    /// Writes a `u64` into the hasher.
    pub fn writeU64(*_, val: u64) {
        _.inner.writeU64(val);
    }

    /// Writes a `u128` into the hasher.
    pub fn writeU128(*_, val: u128) {
        _.inner.writeU128(val);
    }

    /// Writes a `usize` into the hasher.
    pub fn writeUsize(*_, val: usize) {
        _.inner.writeUsize(val);
    }

    /// Writes a UTF-8 string with `0xff` terminator into the hasher.
    pub fn writeStr(*_, s: string) {
        _.inner.writeStr(s);
    }

    /// Finalizes and returns the 64-bit hash digest.
    pub fn finish() -> u64 {
        return _.inner.finish();
    }
}

// ---------------------------------------------------------------------------
// 4. 128-bit SipHash Output (`sip128::Hash128`) & `Hasher128` Trait
// ---------------------------------------------------------------------------

/// A 128-bit (`2x64`) hash output produced by SipHash-128.
///
/// Mirrors `siphasher::sip128::Hash128` including constant-time equality
/// comparison (`ctEq`) and `u128` / `[16]u8` / `(u64, u64)` conversions.
@[Copy, Clone, Debug, Default, Hash]
pub struct Hash128 {
    /// Lower 64-bit half of the 128-bit digest.
    pub h1: u64,
    /// Upper 64-bit half of the 128-bit digest.
    pub h2: u64,

    /// Constructs a `Hash128` from two 64-bit halves `(h1, h2)`.
    pub static fn new(h1: u64, h2: u64) -> Hash128 {
        return Hash128{ h1: h1, h2: h2 };
    }

    /// Constructs a `Hash128` from a `u128` value (`impl From<u128> for Hash128`).
    pub static fn fromU128(v: u128) -> Hash128 {
        return Hash128{
            h1: (v & 0xFFFFFFFFFFFFFFFF) as u64,
            h2: ((v >> 64) & 0xFFFFFFFFFFFFFFFF) as u64,
        };
    }

    /// Constructs a `Hash128` from a 16-byte little-endian array.
    pub static fn fromBytes(bytes: [16]u8) -> Hash128 {
        return Hash128{
            h1: loadU64Le(bytes[0..16], 0 as usize),
            h2: loadU64Le(bytes[0..16], 8 as usize),
        };
    }

    /// Constant-time equality comparison to avoid timing side-channels.
    ///
    /// Mirrors `impl PartialEq for Hash128` in `sip128.rs`.
    pub fn ctEq(other: Hash128) -> bool {
        const diff: u64 = (_.h1 ^ other.h1) | (_.h2 ^ other.h2);
        return diff == 0;
    }

    /// Converts the 128-bit digest into a 16-byte little-endian array.
    pub fn asBytes() -> [16]u8 {
        let out: [16]u8 = [0; 16];
        storeU64Le(out[0..16], 0 as usize, _.h1);
        storeU64Le(out[0..16], 8 as usize, _.h2);
        return out;
    }

    /// Converts the 128-bit digest into a `u128` (`impl From<Hash128> for u128`).
    pub fn asU128() -> u128 {
        return (_.h1 as u128) | ((_.h2 as u128) << 64);
    }

    /// Converts the 128-bit digest into a `(h1, h2)` `SipKey` pair (`as_u64`).
    pub fn asU64Pair() -> SipKey {
        return SipKey{ k0: _.h1, k1: _.h2 };
    }

    /// Formats the 16-byte little-endian digest as 32 lowercase hexadecimal ASCII bytes.
    ///
    /// Returns the number of bytes written (`32`), or `0` if `out.len < 32`.
    pub fn toHex(out: []u8) -> usize {
        if (out.len < 32) {
            return 0;
        }
        const HEX: string = "0123456789abcdef";
        const raw = _.asBytes();
        let i: usize = 0;
        while (i < 16) {
            const b = raw[i];
            out[i * 2] = HEX[(b >> 4) as usize];
            out[i * 2 + 1] = HEX[(b & 0x0f) as usize];
            i += 1;
        }
        return 32;
    }
}

/// Trait for streaming hashers capable of producing a 128-bit (`Hash128`) output.
///
/// Mirrors `pub trait Hasher128` in `siphasher::sip128`.
pub trait Hasher128 {
    /// Returns the 128-bit hash digest without mutating internal state.
    pub fn finish128() -> Hash128;
}

/// Generic conversion trait mirroring `core::convert::From<u128>`.
pub trait FromU128 {
    /// Converts a `u128` value into `Self`.
    pub static fn fromRawU128(v: u128) -> Self;
}

impl FromU128 for Hash128 {
    /// Converts a `u128` value into a `Hash128`.
    pub static fn fromRawU128(v: u128) -> Hash128 {
        return Hash128.fromU128(v);
    }
}

// ---------------------------------------------------------------------------
// 5. SipHash128-2-4 Streaming Hasher (`sip128::SipHasher24`)
// ---------------------------------------------------------------------------

/// An implementation of SipHash128 2-4.
///
/// Mirrors `siphasher::sip128::SipHasher24`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher24_128 {
    /// Internal state lane `v0`.
    pub v0: u64,
    /// Internal state lane `v1` (initialized with `k1 ^ 0x646f72616e646f83`).
    pub v1: u64,
    /// Internal state lane `v2`.
    pub v2: u64,
    /// Internal state lane `v3`.
    pub v3: u64,
    /// Partial 8-byte tail buffer.
    pub buf: [8]u8,
    /// Valid byte count in `buf` (`0..8`).
    pub buf_len: usize,
    /// Total ingested bytes.
    pub total_len: u64,
    /// Key half `k0`.
    pub k0: u64,
    /// Key half `k1`.
    pub k1: u64,

    /// Initializes a `SipHasher24_128` keyed with `(k0, k1)`.
    pub static fn init(k0: u64, k1: u64) -> SipHasher24_128 {
        return SipHasher24_128{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP128_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
            buf: [0; 8],
            buf_len: 0,
            total_len: 0,
            k0: k0,
            k1: k1,
        };
    }

    /// Creates a new `SipHasher24_128` with both initial keys set to `0`.
    pub static fn new() -> SipHasher24_128 {
        return SipHasher24_128.init(0, 0);
    }

    /// Creates a `SipHasher24_128` keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher24_128 {
        return SipHasher24_128.init(key0, key1);
    }

    /// Creates a `SipHasher24_128` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher24_128 {
        const k = SipKey.fromBytes(key_bytes);
        return SipHasher24_128.init(k.k0, k.k1);
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return SipKey{ k0: _.k0, k1: _.k1 };
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return SipKey{ k0: _.k0, k1: _.k1 }.toBytes();
    }

    /// Resets the hasher state back to its initial 128-bit keyed state.
    pub fn reset(*_) {
        _.v0 = _.k0 ^ SIP_C0;
        _.v1 = _.k1 ^ SIP128_C1;
        _.v2 = _.k0 ^ SIP_C2;
        _.v3 = _.k1 ^ SIP_C3;
        _.buf = [0; 8];
        _.buf_len = 0;
        _.total_len = 0;
    }

    /// Absorbs a single 64-bit message block `m` using 2 SipRounds.
    pub fn compress(*_, m: u64) {
        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ m };
        s = sipRound(s);
        s = sipRound(s);
        _.v0 = s.v0 ^ m;
        _.v1 = s.v1;
        _.v2 = s.v2;
        _.v3 = s.v3;
    }

    /// Writes a slice of bytes into the streaming 128-bit hasher.
    pub fn write(*_, data: string) {
        _.total_len += data.len as u64;
        let i: usize = 0;

        if (_.buf_len > 0) {
            const need: usize = (8 as usize) - _.buf_len;
            const take: usize = if (data.len < need) { data.len } else { need };
            if (take > 0) {
                @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
                _.buf_len += take;
                i += take;
            }
            if (_.buf_len == 8) {
                const m = loadLe64(_.buf[0..8], 0 as usize);
                _.compress(m);
                _.buf_len = 0;
            }
        }

        while (i + 32 <= data.len) {
            _.compress(loadLe64(data, i));
            _.compress(loadLe64(data, i + 8));
            _.compress(loadLe64(data, i + 16));
            _.compress(loadLe64(data, i + 24));
            i += 32;
        }

        while (i + 8 <= data.len) {
            const m = loadLe64(data, i);
            _.compress(m);
            i += 8;
        }

        const rem: usize = data.len - i;
        if (rem > 0) {
            @memcpy(_.buf[_.buf_len .. _.buf_len + rem], data[i..data.len]);
            _.buf_len += rem;
        }
    }

    /// Writes a single `u8`.
    pub fn writeU8(*_, val: u8) {
        let b: [1]u8 = [val];
        _.write(b[0..1]);
    }

    /// Writes a little-endian `u16`.
    pub fn writeU16(*_, val: u16) {
        let b: [2]u8 = [(val & 0xFF) as u8, ((val >> 8) & 0xFF) as u8];
        _.write(b[0..2]);
    }

    /// Writes a little-endian `u32`.
    pub fn writeU32(*_, val: u32) {
        let b: [4]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 24) & 0xFF) as u8,
        ];
        _.write(b[0..4]);
    }

    /// Writes a little-endian `u64`.
    pub fn writeU64(*_, val: u64) {
        let b: [8]u8 = [0; 8];
        storeU64Le(b[0..8], 0 as usize, val);
        _.write(b[0..8]);
    }

    /// Writes a little-endian `usize`.
    pub fn writeUsize(*_, val: usize) {
        _.writeU64(val as u64);
    }

    /// Internal 128-bit finalization helper (returns `Hash128`).
    fn finalize128() -> Hash128 {
        let last: u64 = (_.total_len & 0xFF) << 56;
        let k: usize = 0;
        while (k < _.buf_len) {
            last |= (_.buf[k] as u64) << ((k * 8) as u6);
            k += 1;
        }

        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ last };
        s = sipRound(s);
        s = sipRound(s);
        s.v0 ^= last;

        s.v2 ^= 0xee;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        const h1: u64 = s.v0 ^ s.v1 ^ s.v2 ^ s.v3;

        s.v1 ^= 0xdd;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        const h2: u64 = s.v0 ^ s.v1 ^ s.v2 ^ s.v3;

        return Hash128{ h1: h1, h2: h2 };
    }

    /// Returns the upper 64-bit half (`h2`) matching `impl Hasher for sip128::SipHasher24`.
    pub fn finish() -> u64 {
        return _.finalize128().h2;
    }

    /// Hashes a byte slice in one shot into a `Hash128`.
    pub fn hash(bytes: string) -> Hash128 {
        let copy = SipHasher24_128{
            v0: _.v0,
            v1: _.v1,
            v2: _.v2,
            v3: _.v3,
            buf: _.buf,
            buf_len: _.buf_len,
            total_len: _.total_len,
            k0: _.k0,
            k1: _.k1,
        };
        copy.write(bytes);
        return copy.finalize128();
    }
}

impl Hasher128 for SipHasher24_128 {
    /// Finalizes and returns the 128-bit SipHash128-2-4 digest.
    pub fn finish128() -> Hash128 {
        return _.finalize128();
    }
}

// ---------------------------------------------------------------------------
// 6. SipHash128-1-3 Streaming Hasher (`sip128::SipHasher13`)
// ---------------------------------------------------------------------------

/// An implementation of SipHash128 1-3.
///
/// Mirrors `siphasher::sip128::SipHasher13`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher13_128 {
    /// Internal state lane `v0`.
    pub v0: u64,
    /// Internal state lane `v1` (initialized with `k1 ^ 0x646f72616e646f83`).
    pub v1: u64,
    /// Internal state lane `v2`.
    pub v2: u64,
    /// Internal state lane `v3`.
    pub v3: u64,
    /// Partial 8-byte tail buffer.
    pub buf: [8]u8,
    /// Valid byte count in `buf` (`0..8`).
    pub buf_len: usize,
    /// Total ingested bytes.
    pub total_len: u64,
    /// Key half `k0`.
    pub k0: u64,
    /// Key half `k1`.
    pub k1: u64,

    /// Initializes a `SipHasher13_128` keyed with `(k0, k1)`.
    pub static fn init(k0: u64, k1: u64) -> SipHasher13_128 {
        return SipHasher13_128{
            v0: k0 ^ SIP_C0,
            v1: k1 ^ SIP128_C1,
            v2: k0 ^ SIP_C2,
            v3: k1 ^ SIP_C3,
            buf: [0; 8],
            buf_len: 0,
            total_len: 0,
            k0: k0,
            k1: k1,
        };
    }

    /// Creates a new `SipHasher13_128` with both initial keys set to `0`.
    pub static fn new() -> SipHasher13_128 {
        return SipHasher13_128.init(0, 0);
    }

    /// Creates a `SipHasher13_128` keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher13_128 {
        return SipHasher13_128.init(key0, key1);
    }

    /// Creates a `SipHasher13_128` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher13_128 {
        const k = SipKey.fromBytes(key_bytes);
        return SipHasher13_128.init(k.k0, k.k1);
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return SipKey{ k0: _.k0, k1: _.k1 };
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return SipKey{ k0: _.k0, k1: _.k1 }.toBytes();
    }

    /// Resets the hasher state back to its initial 128-bit keyed state.
    pub fn reset(*_) {
        _.v0 = _.k0 ^ SIP_C0;
        _.v1 = _.k1 ^ SIP128_C1;
        _.v2 = _.k0 ^ SIP_C2;
        _.v3 = _.k1 ^ SIP_C3;
        _.buf = [0; 8];
        _.buf_len = 0;
        _.total_len = 0;
    }

    /// Absorbs a single 64-bit message block `m` using 1 SipRound.
    pub fn compress(*_, m: u64) {
        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ m };
        s = sipRound(s);
        _.v0 = s.v0 ^ m;
        _.v1 = s.v1;
        _.v2 = s.v2;
        _.v3 = s.v3;
    }

    /// Writes a slice of bytes into the streaming 128-bit hasher.
    pub fn write(*_, data: string) {
        _.total_len += data.len as u64;
        let i: usize = 0;

        if (_.buf_len > 0) {
            const need: usize = (8 as usize) - _.buf_len;
            const take: usize = if (data.len < need) { data.len } else { need };
            if (take > 0) {
                @memcpy(_.buf[_.buf_len .. _.buf_len + take], data[0..take]);
                _.buf_len += take;
                i += take;
            }
            if (_.buf_len == 8) {
                const m = loadLe64(_.buf[0..8], 0 as usize);
                _.compress(m);
                _.buf_len = 0;
            }
        }

        while (i + 32 <= data.len) {
            _.compress(loadLe64(data, i));
            _.compress(loadLe64(data, i + 8));
            _.compress(loadLe64(data, i + 16));
            _.compress(loadLe64(data, i + 24));
            i += 32;
        }

        while (i + 8 <= data.len) {
            const m = loadLe64(data, i);
            _.compress(m);
            i += 8;
        }

        const rem: usize = data.len - i;
        if (rem > 0) {
            @memcpy(_.buf[_.buf_len .. _.buf_len + rem], data[i..data.len]);
            _.buf_len += rem;
        }
    }

    /// Writes a single `u8`.
    pub fn writeU8(*_, val: u8) {
        let b: [1]u8 = [val];
        _.write(b[0..1]);
    }

    /// Writes a little-endian `u16`.
    pub fn writeU16(*_, val: u16) {
        let b: [2]u8 = [(val & 0xFF) as u8, ((val >> 8) & 0xFF) as u8];
        _.write(b[0..2]);
    }

    /// Writes a little-endian `u32`.
    pub fn writeU32(*_, val: u32) {
        let b: [4]u8 = [
            (val & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 24) & 0xFF) as u8,
        ];
        _.write(b[0..4]);
    }

    /// Writes a little-endian `u64`.
    pub fn writeU64(*_, val: u64) {
        let b: [8]u8 = [0; 8];
        storeU64Le(b[0..8], 0 as usize, val);
        _.write(b[0..8]);
    }

    /// Writes a little-endian `usize`.
    pub fn writeUsize(*_, val: usize) {
        _.writeU64(val as u64);
    }

    /// Internal 128-bit finalization helper (returns `Hash128`).
    fn finalize128() -> Hash128 {
        let last: u64 = (_.total_len & 0xFF) << 56;
        let k: usize = 0;
        while (k < _.buf_len) {
            last |= (_.buf[k] as u64) << ((k * 8) as u6);
            k += 1;
        }

        let s = SipState{ v0: _.v0, v1: _.v1, v2: _.v2, v3: _.v3 ^ last };
        s = sipRound(s);
        s.v0 ^= last;

        s.v2 ^= 0xee;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        const h1: u64 = s.v0 ^ s.v1 ^ s.v2 ^ s.v3;

        s.v1 ^= 0xdd;
        s = sipRound(s);
        s = sipRound(s);
        s = sipRound(s);
        const h2: u64 = s.v0 ^ s.v1 ^ s.v2 ^ s.v3;

        return Hash128{ h1: h1, h2: h2 };
    }

    /// Returns the upper 64-bit half (`h2`) matching `impl Hasher for sip128::SipHasher13`.
    pub fn finish() -> u64 {
        return _.finalize128().h2;
    }

    /// Hashes a byte slice in one shot into a `Hash128`.
    pub fn hash(bytes: string) -> Hash128 {
        let copy = SipHasher13_128{
            v0: _.v0,
            v1: _.v1,
            v2: _.v2,
            v3: _.v3,
            buf: _.buf,
            buf_len: _.buf_len,
            total_len: _.total_len,
            k0: _.k0,
            k1: _.k1,
        };
        copy.write(bytes);
        return copy.finalize128();
    }
}

impl Hasher128 for SipHasher13_128 {
    /// Finalizes and returns the 128-bit SipHash128-1-3 digest.
    pub fn finish128() -> Hash128 {
        return _.finalize128();
    }
}

// ---------------------------------------------------------------------------
// 7. Default `SipHasher128` Wrapper (`sip128::SipHasher`) & One-Shot Helpers
// ---------------------------------------------------------------------------

/// Default SipHash128 2-4 wrapper matching `siphasher::sip128::SipHasher`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SipHasher128 {
    /// Underlying `SipHasher24_128` instance.
    pub inner: SipHasher24_128,

    /// Creates a new `SipHasher128` with both initial keys set to `0`.
    pub static fn new() -> SipHasher128 {
        return SipHasher128{ inner: SipHasher24_128.new() };
    }

    /// Creates a `SipHasher128` keyed off the provided 64-bit keys.
    pub static fn newWithKeys(key0: u64, key1: u64) -> SipHasher128 {
        return SipHasher128{ inner: SipHasher24_128.newWithKeys(key0, key1) };
    }

    /// Creates a `SipHasher128` from a 16-byte little-endian key.
    pub static fn newWithKey(key_bytes: [16]u8) -> SipHasher128 {
        return SipHasher128{ inner: SipHasher24_128.newWithKey(key_bytes) };
    }

    /// Returns the `(k0, k1)` keys used by this hasher.
    pub fn keys() -> SipKey {
        return _.inner.keys();
    }

    /// Returns the 16-byte little-endian key used by this hasher.
    pub fn key() -> [16]u8 {
        return _.inner.key();
    }

    /// Resets the hasher back to its initial 128-bit keyed state.
    pub fn reset(*_) {
        _.inner.reset();
    }

    /// Hashes a byte slice in one shot into a `Hash128`.
    pub fn hash(bytes: string) -> Hash128 {
        return _.inner.hash(bytes);
    }

    /// Writes a slice of bytes into the hasher.
    pub fn write(*_, data: string) {
        _.inner.write(data);
    }

    /// Writes a `u8` into the hasher.
    pub fn writeU8(*_, val: u8) {
        _.inner.writeU8(val);
    }

    /// Writes a `u16` into the hasher.
    pub fn writeU16(*_, val: u16) {
        _.inner.writeU16(val);
    }

    /// Writes a `u32` into the hasher.
    pub fn writeU32(*_, val: u32) {
        _.inner.writeU32(val);
    }

    /// Writes a `u64` into the hasher.
    pub fn writeU64(*_, val: u64) {
        _.inner.writeU64(val);
    }

    /// Writes a `usize` into the hasher.
    pub fn writeUsize(*_, val: usize) {
        _.inner.writeUsize(val);
    }

    /// Returns the upper 64-bit half (`h2`) of the 128-bit digest.
    pub fn finish() -> u64 {
        return _.inner.finish();
    }
}

impl Hasher128 for SipHasher128 {
    /// Finalizes and returns the 128-bit SipHash128-2-4 digest.
    pub fn finish128() -> Hash128 {
        return _.inner.finish128();
    }
}

/// Computes SipHash128-2-4 with 128-bit key `(k0, k1)` over `data`.
pub fn siphash24_128(k0: u64, k1: u64, data: string) -> Hash128 {
    let h = SipHasher24_128.init(k0, k1);
    h.write(data);
    return h.finish128();
}

/// Computes SipHash128-2-4 with a 16-byte little-endian key over `data`.
pub fn siphash24_128WithKey(key: [16]u8, data: string) -> Hash128 {
    let h = SipHasher24_128.newWithKey(key);
    h.write(data);
    return h.finish128();
}

/// Computes SipHash128-1-3 with 128-bit key `(k0, k1)` over `data`.
pub fn siphash13_128(k0: u64, k1: u64, data: string) -> Hash128 {
    let h = SipHasher13_128.init(k0, k1);
    h.write(data);
    return h.finish128();
}

/// Computes SipHash128-1-3 with a 16-byte little-endian key over `data`.
pub fn siphash13_128WithKey(key: [16]u8, data: string) -> Hash128 {
    let h = SipHasher13_128.newWithKey(key);
    h.write(data);
    return h.finish128();
}

// ---------------------------------------------------------------------------
// 8. Serde Feature-Gated Binary Serialization Helpers (@cfg(feature = "serde"))
// ---------------------------------------------------------------------------

/// Serializes a `SipState` into a 32-byte little-endian buffer (`serde` parity).
@cfg(feature = "serde")
pub fn serializeSipState(state: SipState) -> [32]u8 {
    let out: [32]u8 = [0; 32];
    storeU64Le(out[0..32], 0 as usize, state.v0);
    storeU64Le(out[0..32], 8 as usize, state.v1);
    storeU64Le(out[0..32], 16 as usize, state.v2);
    storeU64Le(out[0..32], 24 as usize, state.v3);
    return out;
}

/// Deserializes a `SipState` from a 32-byte little-endian buffer (`serde` parity).
@cfg(feature = "serde")
pub fn deserializeSipState(buf: [32]u8) -> SipState {
    return SipState{
        v0: loadU64Le(buf[0..32], 0 as usize),
        v1: loadU64Le(buf[0..32], 8 as usize),
        v2: loadU64Le(buf[0..32], 16 as usize),
        v3: loadU64Le(buf[0..32], 24 as usize),
    };
}

/// Serializes a `Hash128` into a 16-byte little-endian buffer (`serde` parity).
@cfg(feature = "serde")
pub fn serializeHash128(h: Hash128) -> [16]u8 {
    return h.asBytes();
}

/// Deserializes a `Hash128` from a 16-byte little-endian buffer (`serde` parity).
@cfg(feature = "serde")
pub fn deserializeHash128(buf: [16]u8) -> Hash128 {
    return Hash128.fromBytes(buf);
}

// ---------------------------------------------------------------------------
// 9. Official Aumasson-Bernstein Reference Test Vectors & Self-Verification
//    (1:1 Parity with `tests.rs` & `tests128.rs`)
// ---------------------------------------------------------------------------

/// Official reference key half `k0 = 0x0706050403020100`.
pub const SIP_REF_K0: u64 = ((0x07060504 as u64) << 32) | (0x03020100 as u64);
/// Official reference key half `k1 = 0x0f0e0d0c0b0a0908`.
pub const SIP_REF_K1: u64 = ((0x0f0e0d0c as u64) << 32) | (0x0b0a0908 as u64);

/// Official 64-entry SipHash-1-3 test vectors for message lengths `0..63`
/// with key `00 01 .. 0f` and input `00 01 .. (len-1)`.
pub const SIPHASH13_TEST_VECTORS: [64][8]u8 = [
    [0xdc, 0xc4, 0x0f, 0x05, 0x58, 0x01, 0xac, 0xab],
    [0x93, 0xca, 0x57, 0x7d, 0xf3, 0x9b, 0xf4, 0xc9],
    [0x4d, 0xd4, 0xc7, 0x4d, 0x02, 0x9b, 0xcb, 0x82],
    [0xfb, 0xf7, 0xdd, 0xe7, 0xb8, 0x0a, 0xf8, 0x8b],
    [0x28, 0x83, 0xd3, 0x88, 0x60, 0x57, 0x75, 0xcf],
    [0x67, 0x3b, 0x53, 0x49, 0x2f, 0xd5, 0xf9, 0xde],
    [0xa7, 0x22, 0x9f, 0xc5, 0x50, 0x2b, 0x0d, 0xc5],
    [0x40, 0x11, 0xb1, 0x9b, 0x98, 0x7d, 0x92, 0xd3],
    [0x8e, 0x9a, 0x29, 0x8d, 0x11, 0x95, 0x90, 0x36],
    [0xe4, 0x3d, 0x06, 0x6c, 0xb3, 0x8e, 0xa4, 0x25],
    [0x7f, 0x09, 0xff, 0x92, 0xee, 0x85, 0xde, 0x79],
    [0x52, 0xc3, 0x4d, 0xf9, 0xc1, 0x18, 0xc1, 0x70],
    [0xa2, 0xd9, 0xb4, 0x57, 0xb1, 0x84, 0xa3, 0x78],
    [0xa7, 0xff, 0x29, 0x12, 0x0c, 0x76, 0x6f, 0x30],
    [0x34, 0x5d, 0xf9, 0xc0, 0x11, 0xa1, 0x5a, 0x60],
    [0x56, 0x99, 0x51, 0x2a, 0x6d, 0xd8, 0x20, 0xd3],
    [0x66, 0x8b, 0x90, 0x7d, 0x1a, 0xdd, 0x4f, 0xcc],
    [0x0c, 0xd8, 0xdb, 0x63, 0x90, 0x68, 0xf2, 0x9c],
    [0x3e, 0xe6, 0x73, 0xb4, 0x9c, 0x38, 0xfc, 0x8f],
    [0x1c, 0x7d, 0x29, 0x8d, 0xe5, 0x9d, 0x1f, 0xf2],
    [0x40, 0xe0, 0xcc, 0xa6, 0x46, 0x2f, 0xdc, 0xc0],
    [0x44, 0xf8, 0x45, 0x2b, 0xfe, 0xab, 0x92, 0xb9],
    [0x2e, 0x87, 0x20, 0xa3, 0x9b, 0x7b, 0xfe, 0x7f],
    [0x23, 0xc1, 0xe6, 0xda, 0x7f, 0x0e, 0x5a, 0x52],
    [0x8c, 0x9c, 0x34, 0x67, 0xb2, 0xae, 0x64, 0xf4],
    [0x79, 0x09, 0x5b, 0x70, 0x28, 0x59, 0xcd, 0x45],
    [0xa5, 0x13, 0x99, 0xca, 0xe3, 0x35, 0x3e, 0x3a],
    [0x35, 0x3b, 0xde, 0x4a, 0x4e, 0xc7, 0x1d, 0xa9],
    [0x0d, 0xd0, 0x6c, 0xef, 0x02, 0xed, 0x0b, 0xfb],
    [0xf4, 0xe1, 0xb1, 0x4a, 0xb4, 0x3c, 0xd9, 0x88],
    [0x63, 0xe6, 0xc5, 0x43, 0xd6, 0x11, 0x0f, 0x54],
    [0xbc, 0xd1, 0x21, 0x8c, 0x1f, 0xdd, 0x70, 0x23],
    [0x0d, 0xb6, 0xa7, 0x16, 0x6c, 0x7b, 0x15, 0x81],
    [0xbf, 0xf9, 0x8f, 0x7a, 0xe5, 0xb9, 0x54, 0x4d],
    [0x3e, 0x75, 0x2a, 0x1f, 0x78, 0x12, 0x9f, 0x75],
    [0x91, 0x6b, 0x18, 0xbf, 0xbe, 0xa3, 0xa1, 0xce],
    [0x06, 0x62, 0xa2, 0xad, 0xd3, 0x08, 0xf5, 0x2c],
    [0x57, 0x30, 0xc3, 0xa3, 0x2d, 0x1c, 0x10, 0xb6],
    [0xa1, 0x36, 0x3a, 0xae, 0x96, 0x74, 0xf4, 0xb3],
    [0x92, 0x83, 0x10, 0x7b, 0x54, 0x57, 0x6b, 0x62],
    [0x31, 0x15, 0xe4, 0x99, 0x32, 0x36, 0xd2, 0xc1],
    [0x44, 0xd9, 0x1a, 0x3f, 0x92, 0xc1, 0x7c, 0x66],
    [0x25, 0x88, 0x13, 0xc8, 0xfe, 0x4f, 0x70, 0x65],
    [0xa6, 0x49, 0x89, 0xc2, 0xd1, 0x80, 0xf2, 0x24],
    [0x6b, 0x87, 0xf8, 0xfa, 0xed, 0x1c, 0xca, 0xc2],
    [0x96, 0x21, 0x04, 0x9f, 0xfc, 0x4b, 0x16, 0xc2],
    [0x23, 0xd6, 0xb1, 0x68, 0x93, 0x9c, 0x6e, 0xa1],
    [0xfd, 0x14, 0x51, 0x8b, 0x9c, 0x16, 0xfb, 0x49],
    [0x46, 0x4c, 0x07, 0xdf, 0xf8, 0x43, 0x31, 0x9f],
    [0xb3, 0x86, 0xcc, 0x12, 0x24, 0xaf, 0xfd, 0xc6],
    [0x8f, 0x09, 0x52, 0x0a, 0xd1, 0x49, 0xaf, 0x7e],
    [0x9a, 0x2f, 0x29, 0x9d, 0x55, 0x13, 0xf3, 0x1c],
    [0x12, 0x1f, 0xf4, 0xa2, 0xdd, 0x30, 0x4a, 0xc4],
    [0xd0, 0x1e, 0xa7, 0x43, 0x89, 0xe9, 0xfa, 0x36],
    [0xe6, 0xbc, 0xf0, 0x73, 0x4c, 0xb3, 0x8f, 0x31],
    [0x80, 0xe9, 0xa7, 0x70, 0x36, 0xbf, 0x7a, 0xa2],
    [0x75, 0x6d, 0x3c, 0x24, 0xdb, 0xc0, 0xbc, 0xb4],
    [0x13, 0x15, 0xb7, 0xfd, 0x52, 0xd8, 0xf8, 0x23],
    [0x08, 0x8a, 0x7d, 0xa6, 0x4d, 0x5f, 0x03, 0x8f],
    [0x48, 0xf1, 0xe8, 0xb7, 0xe5, 0xd0, 0x9c, 0xd8],
    [0xee, 0x44, 0xa6, 0xf7, 0xbc, 0xe6, 0xf4, 0xf6],
    [0xf2, 0x37, 0x18, 0x0f, 0xd8, 0x9a, 0xc5, 0xae],
    [0xe0, 0x94, 0x66, 0x4b, 0x15, 0xf6, 0xb2, 0xc3],
    [0xa8, 0xb3, 0xbb, 0xb7, 0x62, 0x90, 0x19, 0x9d],
];

/// Official 64-entry SipHash-2-4 test vectors for message lengths `0..63`
/// with key `00 01 .. 0f` and input `00 01 .. (len-1)`.
pub const SIPHASH24_TEST_VECTORS: [64][8]u8 = [
    [0x31, 0x0e, 0x0e, 0xdd, 0x47, 0xdb, 0x6f, 0x72],
    [0xfd, 0x67, 0xdc, 0x93, 0xc5, 0x39, 0xf8, 0x74],
    [0x5a, 0x4f, 0xa9, 0xd9, 0x09, 0x80, 0x6c, 0x0d],
    [0x2d, 0x7e, 0xfb, 0xd7, 0x96, 0x66, 0x67, 0x85],
    [0xb7, 0x87, 0x71, 0x27, 0xe0, 0x94, 0x27, 0xcf],
    [0x8d, 0xa6, 0x99, 0xcd, 0x64, 0x55, 0x76, 0x18],
    [0xce, 0xe3, 0xfe, 0x58, 0x6e, 0x46, 0xc9, 0xcb],
    [0x37, 0xd1, 0x01, 0x8b, 0xf5, 0x00, 0x02, 0xab],
    [0x62, 0x24, 0x93, 0x9a, 0x79, 0xf5, 0xf5, 0x93],
    [0xb0, 0xe4, 0xa9, 0x0b, 0xdf, 0x82, 0x00, 0x9e],
    [0xf3, 0xb9, 0xdd, 0x94, 0xc5, 0xbb, 0x5d, 0x7a],
    [0xa7, 0xad, 0x6b, 0x22, 0x46, 0x2f, 0xb3, 0xf4],
    [0xfb, 0xe5, 0x0e, 0x86, 0xbc, 0x8f, 0x1e, 0x75],
    [0x90, 0x3d, 0x84, 0xc0, 0x27, 0x56, 0xea, 0x14],
    [0xee, 0xf2, 0x7a, 0x8e, 0x90, 0xca, 0x23, 0xf7],
    [0xe5, 0x45, 0xbe, 0x49, 0x61, 0xca, 0x29, 0xa1],
    [0xdb, 0x9b, 0xc2, 0x57, 0x7f, 0xcc, 0x2a, 0x3f],
    [0x94, 0x47, 0xbe, 0x2c, 0xf5, 0xe9, 0x9a, 0x69],
    [0x9c, 0xd3, 0x8d, 0x96, 0xf0, 0xb3, 0xc1, 0x4b],
    [0xbd, 0x61, 0x79, 0xa7, 0x1d, 0xc9, 0x6d, 0xbb],
    [0x98, 0xee, 0xa2, 0x1a, 0xf2, 0x5c, 0xd6, 0xbe],
    [0xc7, 0x67, 0x3b, 0x2e, 0xb0, 0xcb, 0xf2, 0xd0],
    [0x88, 0x3e, 0xa3, 0xe3, 0x95, 0x67, 0x53, 0x93],
    [0xc8, 0xce, 0x5c, 0xcd, 0x8c, 0x03, 0x0c, 0xa8],
    [0x94, 0xaf, 0x49, 0xf6, 0xc6, 0x50, 0xad, 0xb8],
    [0xea, 0xb8, 0x85, 0x8a, 0xde, 0x92, 0xe1, 0xbc],
    [0xf3, 0x15, 0xbb, 0x5b, 0xb8, 0x35, 0xd8, 0x17],
    [0xad, 0xcf, 0x6b, 0x07, 0x63, 0x61, 0x2e, 0x2f],
    [0xa5, 0xc9, 0x1d, 0xa7, 0xac, 0xaa, 0x4d, 0xde],
    [0x71, 0x65, 0x95, 0x87, 0x66, 0x50, 0xa2, 0xa6],
    [0x28, 0xef, 0x49, 0x5c, 0x53, 0xa3, 0x87, 0xad],
    [0x42, 0xc3, 0x41, 0xd8, 0xfa, 0x92, 0xd8, 0x32],
    [0xce, 0x7c, 0xf2, 0x72, 0x2f, 0x51, 0x27, 0x71],
    [0xe3, 0x78, 0x59, 0xf9, 0x46, 0x23, 0xf3, 0xa7],
    [0x38, 0x12, 0x05, 0xbb, 0x1a, 0xb0, 0xe0, 0x12],
    [0xae, 0x97, 0xa1, 0x0f, 0xd4, 0x34, 0xe0, 0x15],
    [0xb4, 0xa3, 0x15, 0x08, 0xbe, 0xff, 0x4d, 0x31],
    [0x81, 0x39, 0x62, 0x29, 0xf0, 0x90, 0x79, 0x02],
    [0x4d, 0x0c, 0xf4, 0x9e, 0xe5, 0xd4, 0xdc, 0xca],
    [0x5c, 0x73, 0x33, 0x6a, 0x76, 0xd8, 0xbf, 0x9a],
    [0xd0, 0xa7, 0x04, 0x53, 0x6b, 0xa9, 0x3e, 0x0e],
    [0x92, 0x59, 0x58, 0xfc, 0xd6, 0x42, 0x0c, 0xad],
    [0xa9, 0x15, 0xc2, 0x9b, 0xc8, 0x06, 0x73, 0x18],
    [0x95, 0x2b, 0x79, 0xf3, 0xbc, 0x0a, 0xa6, 0xd4],
    [0xf2, 0x1d, 0xf2, 0xe4, 0x1d, 0x45, 0x35, 0xf9],
    [0x87, 0x57, 0x75, 0x19, 0x04, 0x8f, 0x53, 0xa9],
    [0x10, 0xa5, 0x6c, 0xf5, 0xdf, 0xcd, 0x9a, 0xdb],
    [0xeb, 0x75, 0x09, 0x5c, 0xcd, 0x98, 0x6c, 0xd0],
    [0x51, 0xa9, 0xcb, 0x9e, 0xcb, 0xa3, 0x12, 0xe6],
    [0x96, 0xaf, 0xad, 0xfc, 0x2c, 0xe6, 0x66, 0xc7],
    [0x72, 0xfe, 0x52, 0x97, 0x5a, 0x43, 0x64, 0xee],
    [0x5a, 0x16, 0x45, 0xb2, 0x76, 0xd5, 0x92, 0xa1],
    [0xb2, 0x74, 0xcb, 0x8e, 0xbf, 0x87, 0x87, 0x0a],
    [0x6f, 0x9b, 0xb4, 0x20, 0x3d, 0xe7, 0xb3, 0x81],
    [0xea, 0xec, 0xb2, 0xa3, 0x0b, 0x22, 0xa8, 0x7f],
    [0x99, 0x24, 0xa4, 0x3c, 0xc1, 0x31, 0x57, 0x24],
    [0xbd, 0x83, 0x8d, 0x3a, 0xaf, 0xbf, 0x8d, 0xb7],
    [0x0b, 0x1a, 0x2a, 0x32, 0x65, 0xd5, 0x1a, 0xea],
    [0x13, 0x50, 0x79, 0xa3, 0x23, 0x1c, 0xe6, 0x60],
    [0x93, 0x2b, 0x28, 0x46, 0xe4, 0xd7, 0x06, 0x66],
    [0xe1, 0x91, 0x5f, 0x5c, 0xb1, 0xec, 0xa4, 0x6c],
    [0xf3, 0x25, 0x96, 0x5c, 0xa1, 0x6d, 0x62, 0x9f],
    [0x57, 0x5f, 0xf2, 0x8e, 0x60, 0x38, 0x1b, 0xe5],
    [0x72, 0x45, 0x06, 0xeb, 0x4c, 0x32, 0x8a, 0x95],
];

/// Official SipHash128-1-3 empty-input reference vector (16 bytes).
pub const SIPHASH128_13_VEC0: [16]u8 = [
    231, 126, 188, 178, 39, 136, 165, 190,
    253, 98, 219, 106, 221, 48, 48, 1,
];

/// Official SipHash128-2-4 empty-input reference vector (16 bytes).
pub const SIPHASH128_24_VEC0: [16]u8 = [
    163, 129, 127, 4, 186, 37, 168, 230,
    109, 246, 114, 20, 199, 85, 2, 147,
];

/// Verifies all 64 official SipHash-1-3 reference vectors (both one-shot and incremental).
pub fn verifySipHash13Vectors() -> bool {
    let buf: [64]u8 = [0; 64];
    let inc = SipHasher13.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    let t: usize = 0;
    while (t < 64) {
        const expected = u8to64Le8(SIPHASH13_TEST_VECTORS[t][0..8], 0 as usize);
        const oneshot = siphash13(SIP_REF_K0, SIP_REF_K1, buf[0..t]);
        const streamed = inc.finish();
        if (oneshot != expected or streamed != expected) {
            return false;
        }
        buf[t] = t as u8;
        inc.writeU8(t as u8);
        t += 1;
    }
    return true;
}

/// Verifies all 64 official SipHash-2-4 reference vectors (both one-shot and incremental).
pub fn verifySipHash24Vectors() -> bool {
    let buf: [64]u8 = [0; 64];
    let inc = SipHasher24.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    let t: usize = 0;
    while (t < 64) {
        const expected = u8to64Le8(SIPHASH24_TEST_VECTORS[t][0..8], 0 as usize);
        const oneshot = siphash24(SIP_REF_K0, SIP_REF_K1, buf[0..t]);
        const streamed = inc.finish();
        if (oneshot != expected or streamed != expected) {
            return false;
        }
        buf[t] = t as u8;
        inc.writeU8(t as u8);
        t += 1;
    }
    return true;
}

/// Verifies the official SipHash128-1-3 and SipHash128-2-4 empty-input vectors
/// as well as `Hash128` round-trip conversions (`asBytes`, `asU128`, `ctEq`).
pub fn verifySipHash128Vectors() -> bool {
    const h13 = siphash13_128(SIP_REF_K0, SIP_REF_K1, "");
    const e13 = Hash128.fromBytes(SIPHASH128_13_VEC0);
    if (!h13.ctEq(e13)) {
        return false;
    }
    const h24 = siphash24_128(SIP_REF_K0, SIP_REF_K1, "");
    const e24 = Hash128.fromBytes(SIPHASH128_24_VEC0);
    if (!h24.ctEq(e24)) {
        return false;
    }
    const rt = Hash128.fromU128(h24.asU128());
    return rt.ctEq(h24);
}

/// Verifies that every byte of a 64-bit integer contributes to the SipHash digest.
///
/// Mirrors `test_hash_no_bytes_dropped_64` in `tests.rs`.
pub fn verifyNoBytesDropped64() -> bool {
    const val: u64 = ((0xdeadbeef as u64) << 32) | (0xdeadbeef as u64);
    let h0 = SipHasher.new();
    h0.writeU64(val);
    const base = h0.finish();

    let byte: usize = 0;
    while (byte < 8) {
        const mask: u64 = ~((0xff as u64) << ((byte * 8) as u6));
        let h = SipHasher.new();
        h.writeU64(val & mask);
        if (h.finish() == base) {
            return false;
        }
        byte += 1;
    }
    return true;
}

/// Verifies that every byte of a 32-bit integer contributes to the SipHash digest.
///
/// Mirrors `test_hash_no_bytes_dropped_32` in `tests.rs`.
pub fn verifyNoBytesDropped32() -> bool {
    const val: u32 = 0xdeadbeef as u32;
    let h0 = SipHasher.new();
    h0.writeU32(val);
    const base = h0.finish();

    let byte: usize = 0;
    while (byte < 4) {
        const mask: u32 = ~((0xff as u32) << ((byte * 8) as u5));
        let h = SipHasher.new();
        h.writeU32(val & mask);
        if (h.finish() == base) {
            return false;
        }
        byte += 1;
    }
    return true;
}

/// Verifies that mixed short integer writes (`writeU8`, `writeU16`, `writeU32`, `writeU64`)
/// produce identical digests to equivalent raw byte-slice writes.
pub fn verifyShortWriteEquivalence() -> bool {
    let raw: [15]u8 = [
        0x11,
        0x22, 0x33,
        0x44, 0x55, 0x66, 0x77,
        0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff,
    ];
    let h_raw = SipHasher24.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    h_raw.write(raw[0..15]);

    let h_typed = SipHasher24.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    h_typed.writeU8(0x11 as u8);
    h_typed.writeU16(0x3322 as u16);
    h_typed.writeU32(0x77665544 as u32);
    h_typed.writeU64(((0xffeeddcc as u64) << 32) | (0xbbaa9988 as u64));

    if (h_raw.finish() != h_typed.finish()) {
        return false;
    }

    let h128_raw = SipHasher24_128.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    h128_raw.write(raw[0..15]);

    let h128_typed = SipHasher24_128.newWithKeys(SIP_REF_K0, SIP_REF_K1);
    h128_typed.writeU8(0x11 as u8);
    h128_typed.writeU16(0x3322 as u16);
    h128_typed.writeU32(0x77665544 as u32);
    h128_typed.writeU64(((0xffeeddcc as u64) << 32) | (0xbbaa9988 as u64));

    return h128_raw.finish128().ctEq(h128_typed.finish128());
}
