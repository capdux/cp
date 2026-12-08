// Ported 1:1 from tiny-skia@0.12.0 `src/wide/u32x4_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");

/// 4-lane unsigned 32-bit integer SIMD vector.
pub struct U32x4 {
    pub data: [4]u32,

    pub static fn default(): U32x4 {
        return U32x4 { data: [0, 0, 0, 0] };
    }

    pub static fn new(a: [4]u32): U32x4 {
        return U32x4 { data: a };
    }

    pub static fn splat(n: u32): U32x4 {
        return U32x4 { data: [n, n, n, n] };
    }

    pub fn asArray(): [4]u32 {
        return _.data;
    }

    pub fn add(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] +% rhs.data[0],
                _.data[1] +% rhs.data[1],
                _.data[2] +% rhs.data[2],
                _.data[3] +% rhs.data[3],
            ],
        };
    }

    pub fn sub(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] -% rhs.data[0],
                _.data[1] -% rhs.data[1],
                _.data[2] -% rhs.data[2],
                _.data[3] -% rhs.data[3],
            ],
        };
    }

    pub fn mul(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] *% rhs.data[0],
                _.data[1] *% rhs.data[1],
                _.data[2] *% rhs.data[2],
                _.data[3] *% rhs.data[3],
            ],
        };
    }

    pub fn bitAnd(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] & rhs.data[0],
                _.data[1] & rhs.data[1],
                _.data[2] & rhs.data[2],
                _.data[3] & rhs.data[3],
            ],
        };
    }

    pub fn bitOr(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] | rhs.data[0],
                _.data[1] | rhs.data[1],
                _.data[2] | rhs.data[2],
                _.data[3] | rhs.data[3],
            ],
        };
    }

    pub fn bitXor(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                _.data[0] ^ rhs.data[0],
                _.data[1] ^ rhs.data[1],
                _.data[2] ^ rhs.data[2],
                _.data[3] ^ rhs.data[3],
            ],
        };
    }

    pub fn bitNot(): U32x4 {
        return U32x4 {
            data: [
                ~_.data[0],
                ~_.data[1],
                ~_.data[2],
                ~_.data[3],
            ],
        };
    }

    pub fn cmpEq(rhs: U32x4): U32x4 {
        return U32x4 {
            data: [
                if (_.data[0] == rhs.data[0]) 0xFFFFFFFF else 0,
                if (_.data[1] == rhs.data[1]) 0xFFFFFFFF else 0,
                if (_.data[2] == rhs.data[2]) 0xFFFFFFFF else 0,
                if (_.data[3] == rhs.data[3]) 0xFFFFFFFF else 0,
            ],
        };
    }

    pub fn shl(shift: u5): U32x4 {
        return U32x4 {
            data: [
                _.data[0] << shift,
                _.data[1] << shift,
                _.data[2] << shift,
                _.data[3] << shift,
            ],
        };
    }

    pub fn shr(shift: u5): U32x4 {
        return U32x4 {
            data: [
                _.data[0] >> shift,
                _.data[1] >> shift,
                _.data[2] >> shift,
                _.data[3] >> shift,
            ],
        };
    }

    pub fn blend(t: U32x4, f: U32x4): U32x4 {
        return U32x4 {
            data: [
                (t.data[0] & _.data[0]) | (f.data[0] & ~_.data[0]),
                (t.data[1] & _.data[1]) | (f.data[1] & ~_.data[1]),
                (t.data[2] & _.data[2]) | (f.data[2] & ~_.data[2]),
                (t.data[3] & _.data[3]) | (f.data[3] & ~_.data[3]),
            ],
        };
    }

    pub fn eql(rhs: U32x4): bool {
        return _.data[0] == rhs.data[0]
            && _.data[1] == rhs.data[1]
            && _.data[2] == rhs.data[2]
            && _.data[3] == rhs.data[3];
    }
}
