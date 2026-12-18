// Ported 1:1 from tiny-skia@0.12.0 `src/fixed_point.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { boundI64, leftShift, leftShift64, saturateI32FromF32 } from "./math.cp";

/// A 26.6 fixed point.
pub type FDot6 = i32;

/// A 24.8 fixed point.
pub type FDot8 = i32;

/// A 16.16 fixed point.
pub type FDot16 = i32;

pub const fdot6 = struct {
    pub const ONE: FDot6 = 64;

    pub static fn fromI32(n: i32): FDot6 {
        return n << 6;
    }

    pub static fn fromF32(n: f32): FDot6 {
        return saturateI32FromF32(n * 64.0);
    }

    pub static fn floor(n: FDot6): FDot6 {
        return n >> 6;
    }

    pub static fn ceil(n: FDot6): FDot6 {
        return (n +% 63) >> 6;
    }

    pub static fn round(n: FDot6): FDot6 {
        return (n +% 32) >> 6;
    }

    pub static fn toFdot16(n: FDot6): FDot16 {
        return leftShift(n, 10);
    }

    pub static fn div(a: FDot6, b: FDot6): FDot16 {
        if (a >= std.math.minInt(i16) && a <= std.math.maxInt(i16)) {
            return @divTrunc(leftShift(a, 16), b);
        } else {
            return fdot16.div(a, b);
        }
    }

    pub static fn canConvertToFdot16(n: FDot6): bool {
        const max_dot6: i32 = std.math.maxInt(i32) >> (16 - 6);
        if (n == std.math.minInt(i32)) return false;
        const abs_n: i32 = if (n < 0) -n else n;
        return abs_n <= max_dot6;
    }

    pub static fn smallScale(value: u8, dot6: FDot6): u8 {
        const scaled: i32 = (@as(i32, value) * dot6) >> 6;
        return @intCast(scaled & 0xFF);
    }
};

pub const fdot8 = struct {
    /// Extracted from SkScan_Antihair.cpp
    pub static fn fromFdot16(x: FDot16): FDot8 {
        return (x +% 0x80) >> 8;
    }
};

pub const fdot16 = struct {
    pub const HALF: FDot16 = (1 << 16) / 2;
    pub const ONE: FDot16 = 1 << 16;

    /// Converts f32 to 16.16 fixed point with saturation.
    pub static fn fromF32(x: f32): FDot16 {
        return saturateI32FromF32(x * @as(f32, @floatFromInt(ONE)));
    }

    pub static fn toF32(x: FDot16): f32 {
        return @as(f32, @floatFromInt(x)) * (1.0 / 65536.0);
    }

    pub static fn floorToI32(x: FDot16): i32 {
        return x >> 16;
    }

    pub static fn ceilToI32(x: FDot16): i32 {
        return (x +% ONE -% 1) >> 16;
    }

    pub static fn roundToI32(x: FDot16): i32 {
        return (x +% HALF) >> 16;
    }

    /// Multiplies two 16.16 fixed point values.
    pub static fn mul(a: FDot16, b: FDot16): FDot16 {
        const prod: i64 = @as(i64, a) * @as(i64, b);
        return @truncate(prod >> 16);
    }

    /// Divides numer by denom into 16.16 fixed point, clamping to signed 32-bit range.
    pub static fn div(numer: FDot6, denom: FDot6): FDot16 {
        const v: i64 = @divTrunc(leftShift64(@as(i64, numer), 16), @as(i64, denom));
        const n: i64 = boundI64(@as(i64, std.math.minInt(i32)), v, @as(i64, std.math.maxInt(i32)));
        return @intCast(n);
    }

    pub static fn fastDiv(a: FDot6, b: FDot6): FDot16 {
        return @divTrunc(leftShift(a, 16), b);
    }
};
