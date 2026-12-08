// Ported 1:1 from tiny-skia@0.12.0 `src/wide/u16x16_t.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");

/// 16-lane unsigned 16-bit integer SIMD vector (used by lowp raster pipeline).
pub struct U16x16 {
    pub data: [16]u16,

    pub static fn default(): U16x16 {
        return U16x16 { data: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0] };
    }

    pub static fn new(a: [16]u16): U16x16 {
        return U16x16 { data: a };
    }

    pub static fn splat(n: u16): U16x16 {
        return U16x16 { data: [n, n, n, n, n, n, n, n, n, n, n, n, n, n, n, n] };
    }

    pub fn asArray(): [16]u16 {
        return _.data;
    }

    pub fn add(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] +% rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn sub(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] -% rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn mul(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] *% rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn bitAnd(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] & rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn bitOr(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] | rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn bitXor(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] ^ rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn bitNot(): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = ~_.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn shl(shift: u4): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] << shift;
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn shr(shift: u4): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = _.data[i] >> shift;
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn min(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = if (_.data[i] < rhs.data[i]) _.data[i] else rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn max(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = if (_.data[i] > rhs.data[i]) _.data[i] else rhs.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn cmpLe(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = if (_.data[i] <= rhs.data[i]) 0xFFFF else 0;
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn cmpEq(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = if (_.data[i] == rhs.data[i]) 0xFFFF else 0;
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn blend(t: U16x16, e: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = (t.data[i] & _.data[i]) | (e.data[i] & ~_.data[i]);
            i += 1;
        }
        return U16x16 { data: out };
    }

    /// Computes `(a * b + 127) / 255` approximated as `((a * b + 128) + ((a * b + 128) >> 8)) >> 8`,
    /// or Skia's `div255(a * b) = (a * b + 255) >> 8`.
    pub fn div255Mul(rhs: U16x16): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            const prod: u32 = @as(u32, _.data[i]) * @as(u32, rhs.data[i]) + 255;
            out[i] = @truncate(prod >> 8);
            i += 1;
        }
        return U16x16 { data: out };
    }

    /// Computes `255 - x`.
    pub fn inv(): U16x16 {
        let out: [16]u16 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            out[i] = 255 -% _.data[i];
            i += 1;
        }
        return U16x16 { data: out };
    }

    pub fn eql(rhs: U16x16): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.data[i] != rhs.data[i]) return false;
            i += 1;
        }
        return true;
    }
}
