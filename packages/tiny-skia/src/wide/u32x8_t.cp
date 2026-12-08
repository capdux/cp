// Ported 1:1 from tiny-skia@0.12.0 `src/wide/u32x8_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { U32x4 } from "./u32x4_t.cp";

/// 8-lane unsigned 32-bit integer SIMD vector.
pub struct U32x8 {
    pub data: [8]u32,

    pub static fn default(): U32x8 {
        return U32x8 { data: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn new(a: [8]u32): U32x8 {
        return U32x8 { data: a };
    }

    pub static fn fromHalves(lo_v: U32x4, hi_v: U32x4): U32x8 {
        return U32x8 {
            data: [
                lo_v.data[0], lo_v.data[1], lo_v.data[2], lo_v.data[3],
                hi_v.data[0], hi_v.data[1], hi_v.data[2], hi_v.data[3],
            ],
        };
    }

    pub static fn splat(n: u32): U32x8 {
        return U32x8 { data: [n, n, n, n, n, n, n, n] };
    }

    pub fn asArray(): [8]u32 {
        return _.data;
    }

    pub fn lo(): U32x4 {
        return U32x4.new([_.data[0], _.data[1], _.data[2], _.data[3]]);
    }

    pub fn hi(): U32x4 {
        return U32x4.new([_.data[4], _.data[5], _.data[6], _.data[7]]);
    }

    pub fn add(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] +% rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn sub(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] -% rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn mul(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] *% rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn bitAnd(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] & rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn bitOr(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] | rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn bitXor(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] ^ rhs.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn bitNot(): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = ~_.data[i];
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn cmpEq(rhs: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] == rhs.data[i]) 0xFFFFFFFF else 0;
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn shl(shift: u5): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] << shift;
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn shr(shift: u5): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] >> shift;
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn blend(t: U32x8, f: U32x8): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = (t.data[i] & _.data[i]) | (f.data[i] & ~_.data[i]);
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn eql(rhs: U32x8): bool {
        let i: usize = 0;
        while (i < 8) {
            if (_.data[i] != rhs.data[i]) return false;
            i += 1;
        }
        return true;
    }
}
