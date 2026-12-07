// Source: crates.io/fake-simd@0.1.2 (https://github.com/RustCrypto/utils, MIT/Apache-2.0) | Upstream LOC: 108 -> CP LOC: 125 (115.7%)

/// A 4-lane 32-bit unsigned integer fake-SIMD vector (`u32x4`).
pub struct U32x4 {
    pub v0: u32,
    pub v1: u32,
    pub v2: u32,
    pub v3: u32,

    pub static fn init(v0: u32, v1: u32, v2: u32, v3: u32): U32x4 {
        return U32x4{ v0: v0, v1: v1, v2: v2, v3: v3 };
    }

    pub fn add(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 +% rhs.v0,
            v1: _.v1 +% rhs.v1,
            v2: _.v2 +% rhs.v2,
            v3: _.v3 +% rhs.v3,
        };
    }

    pub fn sub(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 -% rhs.v0,
            v1: _.v1 -% rhs.v1,
            v2: _.v2 -% rhs.v2,
            v3: _.v3 -% rhs.v3,
        };
    }

    pub fn bitand(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 & rhs.v0,
            v1: _.v1 & rhs.v1,
            v2: _.v2 & rhs.v2,
            v3: _.v3 & rhs.v3,
        };
    }

    pub fn bitor(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 | rhs.v0,
            v1: _.v1 | rhs.v1,
            v2: _.v2 | rhs.v2,
            v3: _.v3 | rhs.v3,
        };
    }

    pub fn bitxor(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 ^ rhs.v0,
            v1: _.v1 ^ rhs.v1,
            v2: _.v2 ^ rhs.v2,
            v3: _.v3 ^ rhs.v3,
        };
    }

    pub fn shl(amt: usize): U32x4 {
        const s: u5 = @truncate(amt);
        return U32x4{
            v0: _.v0 << s,
            v1: _.v1 << s,
            v2: _.v2 << s,
            v3: _.v3 << s,
        };
    }

    pub fn shlVec(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 << @as(u5, @truncate(rhs.v0)),
            v1: _.v1 << @as(u5, @truncate(rhs.v1)),
            v2: _.v2 << @as(u5, @truncate(rhs.v2)),
            v3: _.v3 << @as(u5, @truncate(rhs.v3)),
        };
    }

    pub fn shr(amt: usize): U32x4 {
        const s: u5 = @truncate(amt);
        return U32x4{
            v0: _.v0 >> s,
            v1: _.v1 >> s,
            v2: _.v2 >> s,
            v3: _.v3 >> s,
        };
    }

    pub fn shrVec(rhs: U32x4): U32x4 {
        return U32x4{
            v0: _.v0 >> @as(u5, @truncate(rhs.v0)),
            v1: _.v1 >> @as(u5, @truncate(rhs.v1)),
            v2: _.v2 >> @as(u5, @truncate(rhs.v2)),
            v3: _.v3 >> @as(u5, @truncate(rhs.v3)),
        };
    }

    pub fn eql(rhs: U32x4): bool {
        return _.v0 == rhs.v0 && _.v1 == rhs.v1 && _.v2 == rhs.v2 && _.v3 == rhs.v3;
    }
}

pub type u32x4 = U32x4;

/// A 2-lane 64-bit unsigned integer fake-SIMD vector (`u64x2`).
pub struct U64x2 {
    pub v0: u64,
    pub v1: u64,

    pub static fn init(v0: u64, v1: u64): U64x2 {
        return U64x2{ v0: v0, v1: v1 };
    }

    pub fn add(rhs: U64x2): U64x2 {
        return U64x2{
            v0: _.v0 +% rhs.v0,
            v1: _.v1 +% rhs.v1,
        };
    }

    pub fn eql(rhs: U64x2): bool {
        return _.v0 == rhs.v0 && _.v1 == rhs.v1;
    }
}

pub type u64x2 = U64x2;
