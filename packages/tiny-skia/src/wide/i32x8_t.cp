// Ported 1:1 from tiny-skia@0.12.0 `src/wide/i32x8_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { I32x4 } from "./i32x4_t.cp";
import { U32x8 } from "./u32x8_t.cp";

/// 8-lane signed 32-bit integer SIMD vector.
pub struct I32x8 {
    pub data: [8]i32,

    pub static fn default(): I32x8 {
        return I32x8 { data: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn new(a: [8]i32): I32x8 {
        return I32x8 { data: a };
    }

    pub static fn fromHalves(lo: I32x4, hi: I32x4): I32x8 {
        return I32x8 {
            data: [
                lo.data[0], lo.data[1], lo.data[2], lo.data[3],
                hi.data[0], hi.data[1], hi.data[2], hi.data[3],
            ],
        };
    }

    pub static fn splat(n: i32): I32x8 {
        return I32x8 { data: [n, n, n, n, n, n, n, n] };
    }

    pub static fn fromU32x8Bitcast(v: U32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @bitCast(v.data[i]);
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn toU32x8Bitcast(): U32x8 {
        let out: [8]u32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @bitCast(_.data[i]);
            i += 1;
        }
        return U32x8 { data: out };
    }

    pub fn asArray(): [8]i32 {
        return _.data;
    }

    pub fn add(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] +% rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn sub(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] -% rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn mul(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] *% rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn bitAnd(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] & rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn bitOr(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] | rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn bitXor(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] ^ rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn bitNot(): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = ~_.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn cmpEq(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] == rhs.data[i]) -1 else 0;
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn cmpGt(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] > rhs.data[i]) -1 else 0;
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn cmpLt(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] < rhs.data[i]) -1 else 0;
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn blend(t: I32x8, f: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = (t.data[i] & _.data[i]) | (f.data[i] & ~_.data[i]);
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn max(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] > rhs.data[i]) _.data[i] else rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn min(rhs: I32x8): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] < rhs.data[i]) _.data[i] else rhs.data[i];
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn eql(rhs: I32x8): bool {
        let i: usize = 0;
        while (i < 8) {
            if (_.data[i] != rhs.data[i]) return false;
            i += 1;
        }
        return true;
    }
}
