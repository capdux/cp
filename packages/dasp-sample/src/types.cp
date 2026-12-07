// Custom non-std audio PCM sample types for dasp_sample (crates.io/dasp_sample@0.11.0)
// Mirrors upstream `src/types.rs`: I11, U11, I20, U20, I24, U24, I48, U48.

const std = @import("std");

// ---------------------------------------------------------------------------
// I11: 11-bit signed PCM sample stored in i16 [-1024, 1023]
// ---------------------------------------------------------------------------

pub const I11_MIN_REP: i16 = -1024;
pub const I11_MAX_REP: i16 = 1023;
pub const I11_TOTAL: i16 = 2048;

pub struct I11 {
    val: i16,

    pub static fn min(): I11 { return I11{ val: I11_MIN_REP }; }
    pub static fn max(): I11 { return I11{ val: I11_MAX_REP }; }
    pub static fn equilibrium(): I11 { return I11{ val: 0 }; }

    pub static fn new(v: i16): I11? {
        if (v > I11_MAX_REP || v < I11_MIN_REP) return null;
        return I11{ val: v };
    }

    pub static fn newUnchecked(v: i16): I11 {
        return I11{ val: v };
    }

    pub static fn fromWrapping(v: i16): I11 {
        let s = I11{ val: v };
        return s.wrapOverflow();
    }

    pub fn inner(): i16 { return _.val; }

    pub fn wrapOverflow(): I11 {
        let cur = _.val;
        while (cur > I11_MAX_REP) { cur -= I11_TOTAL; }
        while (cur < I11_MIN_REP) { cur += I11_TOTAL; }
        return I11{ val: cur };
    }

    pub fn add(other: I11): I11 { return I11.fromWrapping(_.val + other.val); }
    pub fn sub(other: I11): I11 { return I11.fromWrapping(_.val - other.val); }
    pub fn neg(): I11 { return I11.fromWrapping(-_.val); }
    pub fn eql(other: I11): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// U11: 11-bit unsigned PCM sample stored in u16 [0, 2047]
// ---------------------------------------------------------------------------

pub const U11_MIN_REP: u16 = 0;
pub const U11_MAX_REP: u16 = 2047;
pub const U11_EQ_REP: u16 = 1024;
pub const U11_TOTAL: u16 = 2048;

pub struct U11 {
    val: u16,

    pub static fn min(): U11 { return U11{ val: U11_MIN_REP }; }
    pub static fn max(): U11 { return U11{ val: U11_MAX_REP }; }
    pub static fn equilibrium(): U11 { return U11{ val: U11_EQ_REP }; }

    pub static fn new(v: u16): U11? {
        if (v > U11_MAX_REP) return null;
        return U11{ val: v };
    }

    pub static fn newUnchecked(v: u16): U11 {
        return U11{ val: v };
    }

    pub static fn fromWrapping(v: u16): U11 {
        return U11{ val: v % U11_TOTAL };
    }

    pub fn inner(): u16 { return _.val; }
    pub fn add(other: U11): U11 { return U11.fromWrapping(_.val +% other.val); }
    pub fn sub(other: U11): U11 { return U11.fromWrapping(_.val -% other.val); }
    pub fn eql(other: U11): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// I20: 20-bit signed PCM sample stored in i32 [-524288, 524287]
// ---------------------------------------------------------------------------

pub const I20_MIN_REP: i32 = -524288;
pub const I20_MAX_REP: i32 = 524287;
pub const I20_TOTAL: i32 = 1048576;

pub struct I20 {
    val: i32,

    pub static fn min(): I20 { return I20{ val: I20_MIN_REP }; }
    pub static fn max(): I20 { return I20{ val: I20_MAX_REP }; }
    pub static fn equilibrium(): I20 { return I20{ val: 0 }; }

    pub static fn new(v: i32): I20? {
        if (v > I20_MAX_REP || v < I20_MIN_REP) return null;
        return I20{ val: v };
    }

    pub static fn newUnchecked(v: i32): I20 {
        return I20{ val: v };
    }

    pub static fn fromWrapping(v: i32): I20 {
        let cur = v;
        while (cur > I20_MAX_REP) { cur -= I20_TOTAL; }
        while (cur < I20_MIN_REP) { cur += I20_TOTAL; }
        return I20{ val: cur };
    }

    pub fn inner(): i32 { return _.val; }
    pub fn add(other: I20): I20 { return I20.fromWrapping(_.val + other.val); }
    pub fn sub(other: I20): I20 { return I20.fromWrapping(_.val - other.val); }
    pub fn neg(): I20 { return I20.fromWrapping(-_.val); }
    pub fn eql(other: I20): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// U20: 20-bit unsigned PCM sample stored in u32 [0, 1048575]
// ---------------------------------------------------------------------------

pub const U20_MIN_REP: u32 = 0;
pub const U20_MAX_REP: u32 = 1048575;
pub const U20_EQ_REP: u32 = 524288;
pub const U20_TOTAL: u32 = 1048576;

pub struct U20 {
    val: u32,

    pub static fn min(): U20 { return U20{ val: U20_MIN_REP }; }
    pub static fn max(): U20 { return U20{ val: U20_MAX_REP }; }
    pub static fn equilibrium(): U20 { return U20{ val: U20_EQ_REP }; }

    pub static fn new(v: u32): U20? {
        if (v > U20_MAX_REP) return null;
        return U20{ val: v };
    }

    pub static fn newUnchecked(v: u32): U20 {
        return U20{ val: v };
    }

    pub static fn fromWrapping(v: u32): U20 {
        return U20{ val: v % U20_TOTAL };
    }

    pub fn inner(): u32 { return _.val; }
    pub fn add(other: U20): U20 { return U20.fromWrapping(_.val +% other.val); }
    pub fn sub(other: U20): U20 { return U20.fromWrapping(_.val -% other.val); }
    pub fn eql(other: U20): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// I24: 24-bit signed PCM sample stored in i32 [-8388608, 8388607]
// ---------------------------------------------------------------------------

pub const I24_MIN_REP: i32 = -8388608;
pub const I24_MAX_REP: i32 = 8388607;
pub const I24_TOTAL: i32 = 16777216;

pub struct I24 {
    val: i32,

    pub static fn min(): I24 { return I24{ val: I24_MIN_REP }; }
    pub static fn max(): I24 { return I24{ val: I24_MAX_REP }; }
    pub static fn equilibrium(): I24 { return I24{ val: 0 }; }

    pub static fn new(v: i32): I24? {
        if (v > I24_MAX_REP || v < I24_MIN_REP) return null;
        return I24{ val: v };
    }

    pub static fn newUnchecked(v: i32): I24 {
        return I24{ val: v };
    }

    pub static fn fromWrapping(v: i32): I24 {
        let cur = v;
        while (cur > I24_MAX_REP) { cur -= I24_TOTAL; }
        while (cur < I24_MIN_REP) { cur += I24_TOTAL; }
        return I24{ val: cur };
    }

    pub fn inner(): i32 { return _.val; }

    /// Packs the 24-bit sample into 3 little-endian bytes.
    pub fn toLeBytes(): [3]u8 {
        const u: u32 = @bitCast(_.val);
        return [
            (u & 0xFF) as u8,
            ((u >> 8) & 0xFF) as u8,
            ((u >> 16) & 0xFF) as u8,
        ];
    }

    /// Unpacks a 24-bit signed sample from 3 little-endian bytes (sign-extended).
    pub static fn fromLeBytes(b: [3]u8): I24 {
        let u: u32 = (b[0] as u32) | ((b[1] as u32) << 8) | ((b[2] as u32) << 16);
        if ((u & 0x800000) != 0) {
            u |= 0xFF000000;
        }
        const s: i32 = @bitCast(u);
        return I24{ val: s };
    }

    pub fn add(other: I24): I24 { return I24.fromWrapping(_.val + other.val); }
    pub fn sub(other: I24): I24 { return I24.fromWrapping(_.val - other.val); }
    pub fn neg(): I24 { return I24.fromWrapping(-_.val); }
    pub fn eql(other: I24): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// U24: 24-bit unsigned PCM sample stored in u32 [0, 16777215]
// ---------------------------------------------------------------------------

pub const U24_MIN_REP: u32 = 0;
pub const U24_MAX_REP: u32 = 16777215;
pub const U24_EQ_REP: u32 = 8388608;
pub const U24_TOTAL: u32 = 16777216;

pub struct U24 {
    val: u32,

    pub static fn min(): U24 { return U24{ val: U24_MIN_REP }; }
    pub static fn max(): U24 { return U24{ val: U24_MAX_REP }; }
    pub static fn equilibrium(): U24 { return U24{ val: U24_EQ_REP }; }

    pub static fn new(v: u32): U24? {
        if (v > U24_MAX_REP) return null;
        return U24{ val: v };
    }

    pub static fn newUnchecked(v: u32): U24 {
        return U24{ val: v };
    }

    pub static fn fromWrapping(v: u32): U24 {
        return U24{ val: v % U24_TOTAL };
    }

    pub fn inner(): u32 { return _.val; }
    pub fn add(other: U24): U24 { return U24.fromWrapping(_.val +% other.val); }
    pub fn sub(other: U24): U24 { return U24.fromWrapping(_.val -% other.val); }
    pub fn eql(other: U24): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// I48: 48-bit signed PCM sample stored in i64 [-140737488355328, 140737488355327]
// ---------------------------------------------------------------------------

pub const I48_MIN_REP: i64 = -140737488355328;
pub const I48_MAX_REP: i64 = 140737488355327;
pub const I48_TOTAL: i64 = 281474976710656;

pub struct I48 {
    val: i64,

    pub static fn min(): I48 { return I48{ val: I48_MIN_REP }; }
    pub static fn max(): I48 { return I48{ val: I48_MAX_REP }; }
    pub static fn equilibrium(): I48 { return I48{ val: 0 }; }

    pub static fn new(v: i64): I48? {
        if (v > I48_MAX_REP || v < I48_MIN_REP) return null;
        return I48{ val: v };
    }

    pub static fn newUnchecked(v: i64): I48 {
        return I48{ val: v };
    }

    pub static fn fromWrapping(v: i64): I48 {
        let cur = v;
        while (cur > I48_MAX_REP) { cur -= I48_TOTAL; }
        while (cur < I48_MIN_REP) { cur += I48_TOTAL; }
        return I48{ val: cur };
    }

    pub fn inner(): i64 { return _.val; }
    pub fn add(other: I48): I48 { return I48.fromWrapping(_.val + other.val); }
    pub fn sub(other: I48): I48 { return I48.fromWrapping(_.val - other.val); }
    pub fn neg(): I48 { return I48.fromWrapping(-_.val); }
    pub fn eql(other: I48): bool { return _.val == other.val; }
}

// ---------------------------------------------------------------------------
// U48: 48-bit unsigned PCM sample stored in u64 [0, 281474976710655]
// ---------------------------------------------------------------------------

pub const U48_MIN_REP: u64 = 0;
pub const U48_MAX_REP: u64 = 281474976710655;
pub const U48_EQ_REP: u64 = 140737488355328;
pub const U48_TOTAL: u64 = 281474976710656;

pub struct U48 {
    val: u64,

    pub static fn min(): U48 { return U48{ val: U48_MIN_REP }; }
    pub static fn max(): U48 { return U48{ val: U48_MAX_REP }; }
    pub static fn equilibrium(): U48 { return U48{ val: U48_EQ_REP }; }

    pub static fn new(v: u64): U48? {
        if (v > U48_MAX_REP) return null;
        return U48{ val: v };
    }

    pub static fn newUnchecked(v: u64): U48 {
        return U48{ val: v };
    }

    pub static fn fromWrapping(v: u64): U48 {
        return U48{ val: v % U48_TOTAL };
    }

    pub fn inner(): u64 { return _.val; }
    pub fn add(other: U48): U48 { return U48.fromWrapping(_.val +% other.val); }
    pub fn sub(other: U48): U48 { return U48.fromWrapping(_.val -% other.val); }
    pub fn eql(other: U48): bool { return _.val == other.val; }
}
