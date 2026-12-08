// Ported 1:1 from tiny-skia@0.12.0 `src/wide/f32x8_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { F32x4 } from "./f32x4_t.cp";
import { I32x8 } from "./i32x8_t.cp";
import { U32x8 } from "./u32x8_t.cp";
import { approxPowf, saturateI32FromF32 } from "../math.cp";

fn maskF32(cond: bool): f32 {
    const bits: u32 = if (cond) 0xFFFFFFFF else 0;
    return @bitCast(bits);
}

/// 8-lane single-precision floating point SIMD vector (primary type for highp pipeline).
pub struct F32x8 {
    pub data: [8]f32,

    pub static fn default(): F32x8 {
        return F32x8 { data: [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0] };
    }

    pub static fn new(a: [8]f32): F32x8 {
        return F32x8 { data: a };
    }

    pub static fn fromHalves(lo: F32x4, hi: F32x4): F32x8 {
        return F32x8 {
            data: [
                lo.data[0], lo.data[1], lo.data[2], lo.data[3],
                hi.data[0], hi.data[1], hi.data[2], hi.data[3],
            ],
        };
    }

    pub static fn splat(n: f32): F32x8 {
        return F32x8 { data: [n, n, n, n, n, n, n, n] };
    }

    pub static fn fromI32x8(v: I32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @floatFromInt(v.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub static fn fromI32x8Bitcast(v: I32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @bitCast(v.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub static fn fromU32x8Bitcast(v: U32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @bitCast(v.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn toI32x8Bitcast(): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @bitCast(_.data[i]);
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

    pub fn asArray(): [8]f32 {
        return _.data;
    }

    pub fn add(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] + rhs.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn sub(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] - rhs.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn mul(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] * rhs.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn div(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = _.data[i] / rhs.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn neg(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = -_.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn floor(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @floor(_.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn fract(): F32x8 {
        return _.sub(_.floor());
    }

    pub fn normalize(): F32x8 {
        return _.max(F32x8.default()).min(F32x8.splat(1.0));
    }

    pub fn abs(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @abs(_.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn max(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] < rhs.data[i]) rhs.data[i] else _.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn min(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = if (_.data[i] > rhs.data[i]) rhs.data[i] else _.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpEq(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] == rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpNe(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] != rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpGe(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] >= rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpGt(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] > rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpLe(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] <= rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn cmpLt(rhs: F32x8): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = maskF32(_.data[i] < rhs.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn bitAnd(rhs: F32x8): F32x8 {
        return F32x8.fromU32x8Bitcast(_.toU32x8Bitcast().bitAnd(rhs.toU32x8Bitcast()));
    }

    pub fn bitOr(rhs: F32x8): F32x8 {
        return F32x8.fromU32x8Bitcast(_.toU32x8Bitcast().bitOr(rhs.toU32x8Bitcast()));
    }

    pub fn bitXor(rhs: F32x8): F32x8 {
        return F32x8.fromU32x8Bitcast(_.toU32x8Bitcast().bitXor(rhs.toU32x8Bitcast()));
    }

    pub fn blend(t: F32x8, f: F32x8): F32x8 {
        return F32x8.fromU32x8Bitcast(_.toU32x8Bitcast().blend(t.toU32x8Bitcast(), f.toU32x8Bitcast()));
    }

    pub fn isFinite(): F32x8 {
        const exp_mask = U32x8.splat(0x7F800000);
        const bits = _.toU32x8Bitcast();
        const masked = bits.bitAnd(exp_mask);
        const eq = masked.cmpEq(exp_mask);
        return F32x8.fromU32x8Bitcast(eq.bitNot());
    }

    pub fn round(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @round(_.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn roundInt(): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = saturateI32FromF32(@round(_.data[i]));
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn truncInt(): I32x8 {
        let out: [8]i32 = [0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = saturateI32FromF32(@trunc(_.data[i]));
            i += 1;
        }
        return I32x8 { data: out };
    }

    pub fn recipFast(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = 1.0 / _.data[i];
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn recipSqrt(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = 1.0 / @sqrt(_.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn sqrt(): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = @sqrt(_.data[i]);
            i += 1;
        }
        return F32x8 { data: out };
    }

    pub fn powf(exp: f32): F32x8 {
        let out: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
        let i: usize = 0;
        while (i < 8) {
            out[i] = approxPowf(_.data[i], exp);
            i += 1;
        }
        return F32x8 { data: out };
    }
}
