// Ported 1:1 from tiny-skia@0.12.0 `src/wide/f32x16_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { F32x8 } from "./f32x8_t.cp";
import { U16x16 } from "./u16x16_t.cp";

/// 16-lane single-precision floating point SIMD vector (pair of F32x8).
pub struct F32x16 {
    pub lo: F32x8,
    pub hi: F32x8,

    pub static fn default(): F32x16 {
        return F32x16 { lo: F32x8.default(), hi: F32x8.default() };
    }

    pub static fn new(lo: F32x8, hi: F32x8): F32x16 {
        return F32x16 { lo: lo, hi: hi };
    }

    pub static fn splat(n: f32): F32x16 {
        return F32x16 { lo: F32x8.splat(n), hi: F32x8.splat(n) };
    }

    pub fn add(rhs: F32x16): F32x16 {
        return F32x16 { lo: _.lo.add(rhs.lo), hi: _.hi.add(rhs.hi) };
    }

    pub fn sub(rhs: F32x16): F32x16 {
        return F32x16 { lo: _.lo.sub(rhs.lo), hi: _.hi.sub(rhs.hi) };
    }

    pub fn mul(rhs: F32x16): F32x16 {
        return F32x16 { lo: _.lo.mul(rhs.lo), hi: _.hi.mul(rhs.hi) };
    }

    pub fn abs(): F32x16 {
        return F32x16 { lo: _.lo.abs(), hi: _.hi.abs() };
    }

    pub fn cmpGt(rhs: F32x16): F32x16 {
        return F32x16 { lo: _.lo.cmpGt(rhs.lo), hi: _.hi.cmpGt(rhs.hi) };
    }

    pub fn blend(t: F32x16, f: F32x16): F32x16 {
        return F32x16 {
            lo: _.lo.blend(t.lo, f.lo),
            hi: _.hi.blend(t.hi, f.hi),
        };
    }

    pub fn normalize(): F32x16 {
        return F32x16 { lo: _.lo.normalize(), hi: _.hi.normalize() };
    }

    pub fn floor(): F32x16 {
        return F32x16 { lo: _.lo.floor(), hi: _.hi.floor() };
    }

    pub fn sqrt(): F32x16 {
        return F32x16 { lo: _.lo.sqrt(), hi: _.hi.sqrt() };
    }

    pub fn round(): F32x16 {
        return F32x16 { lo: _.lo.round(), hi: _.hi.round() };
    }

    /// Truncates each lane to `u16` and stores into `dst` (matching Skia `save_to_u16x16`).
    pub fn saveToU16x16(dst: *U16x16) {
        let i: usize = 0;
        while (i < 8) {
            const f0 = _.lo.data[i];
            const c0: u16 = if (std.math.isNan(f0) || f0 <= 0.0) 0 else if (f0 >= 65535.0) 65535 else @intFromFloat(f0);
            dst.data[i] = c0;

            const f1 = _.hi.data[i];
            const c1: u16 = if (std.math.isNan(f1) || f1 <= 0.0) 0 else if (f1 >= 65535.0) 65535 else @intFromFloat(f1);
            dst.data[i + 8] = c1;
            i += 1;
        }
    }
}
