// Core WAST assertion value matching engine (`WastRetCore` vs actual `WastArgCore`),
// including IEEE-754 Canonical/Arithmetic NaN patterns and per-lane V128 matching.
// Ported from crates.io/wast@264.0.0 src/core/wast.rs.

import {
    Float32,
    Float64,
    NanPatternKind,
    NanPatternF32,
    NanPatternF64,
    V128Const,
    V128Shape,
} from "../token.cp";
import { WastArgCore, WastArgCoreKind, WastRetCore, WastRetCoreKind } from "../wast.cp";

const std = @import("std");

/// Per-lane SIMD assertion pattern supporting NaN patterns on `f32x4` and `f64x2`.
pub struct V128Pattern {
    pub shape: V128Shape,
    pub raw_bytes: [16]u8,
    pub f32_lanes: [4]NanPatternF32,
    pub f64_lanes: [2]NanPatternF64,

    pub static fn exact(v: V128Const): V128Pattern {
        return V128Pattern {
            shape: v.shape,
            raw_bytes: v.bytes,
            f32_lanes: [
                NanPatternF32.value(Float32.fromBits(0)),
                NanPatternF32.value(Float32.fromBits(0)),
                NanPatternF32.value(Float32.fromBits(0)),
                NanPatternF32.value(Float32.fromBits(0)),
            ],
            f64_lanes: [
                NanPatternF64.value(Float64.fromBits(0)),
                NanPatternF64.value(Float64.fromBits(0)),
            ],
        };
    }

    pub static fn fromF32x4(lanes: [4]NanPatternF32): V128Pattern {
        let p = V128Pattern.exact(V128Const.zero());
        p.shape = V128Shape.F32x4;
        p.f32_lanes = lanes;
        return p;
    }

    pub static fn fromF64x2(lanes: [2]NanPatternF64): V128Pattern {
        let p = V128Pattern.exact(V128Const.zero());
        p.shape = V128Shape.F64x2;
        p.f64_lanes = lanes;
        return p;
    }

    /// Checks whether an actual 16-byte `V128Const` satisfies this `V128Pattern`.
    pub fn matches(actual: V128Const): bool {
        if (_.shape == V128Shape.F32x4) {
            let i: usize = 0;
            while (i < 4) {
                const bits = std.mem.readInt(u32, actual.bytes[i * 4 .. i * 4 + 4][0..4], std.builtin.Endian.little);
                if (!matchesF32Pattern(_.f32_lanes[i], Float32.fromBits(bits))) return false;
                i += 1;
            }
            return true;
        }
        if (_.shape == V128Shape.F64x2) {
            const b0 = std.mem.readInt(u64, actual.bytes[0..8], std.builtin.Endian.little);
            const b1 = std.mem.readInt(u64, actual.bytes[8..16], std.builtin.Endian.little);
            return matchesF64Pattern(_.f64_lanes[0], Float64.fromBits(b0))
                && matchesF64Pattern(_.f64_lanes[1], Float64.fromBits(b1));
        }
        return std.mem.eql(u8, _.raw_bytes[0..], actual.bytes[0..]);
    }
}

/// Checks whether an actual `Float32` satisfies a `NanPatternF32` (exact bit pattern, canonical NaN, or arithmetic NaN).
pub fn matchesF32Pattern(expected: NanPatternF32, actual: Float32): bool {
    return switch (expected.kind) {
        NanPatternKind.CanonicalNan => actual.isCanonicalNan(),
        NanPatternKind.ArithmeticNan => actual.isArithmeticNan(),
        NanPatternKind.Value => expected.val.eqlBits(actual),
    };
}

/// Checks whether an actual `Float64` satisfies a `NanPatternF64` (exact bit pattern, canonical NaN, or arithmetic NaN).
pub fn matchesF64Pattern(expected: NanPatternF64, actual: Float64): bool {
    return switch (expected.kind) {
        NanPatternKind.CanonicalNan => actual.isCanonicalNan(),
        NanPatternKind.ArithmeticNan => actual.isArithmeticNan(),
        NanPatternKind.Value => expected.val.eqlBits(actual),
    };
}

/// Checks whether an actual `WastArgCore` runtime result satisfies an expected `WastRetCore` assertion.
pub fn matchesWastRetCore(expected: *const WastRetCore, actual: *const WastArgCore): bool {
    return switch (expected.kind) {
        WastRetCoreKind.I32 => actual.kind == WastArgCoreKind.I32 && expected.i32_val == actual.i32_val,
        WastRetCoreKind.I64 => actual.kind == WastArgCoreKind.I64 && expected.i64_val == actual.i64_val,
        WastRetCoreKind.F32 => actual.kind == WastArgCoreKind.F32 && matchesF32Pattern(expected.f32_pat, actual.f32_val),
        WastRetCoreKind.F64 => actual.kind == WastArgCoreKind.F64 && matchesF64Pattern(expected.f64_pat, actual.f64_val),
        WastRetCoreKind.V128 => actual.kind == WastArgCoreKind.V128 && std.mem.eql(u8, expected.v128_val.bytes[0..], actual.v128_val.bytes[0..]),
        WastRetCoreKind.RefNull => actual.kind == WastArgCoreKind.RefNull,
        WastRetCoreKind.RefExtern => {
            if (actual.kind != WastArgCoreKind.RefExtern) return false;
            if (hid := expected.host_id) {
                return actual.host_id == hid;
            }
            return true;
        },
        else => false,
    };
}

/// Checks whether a slice of actual results matches a slice of expected `WastRetCore` patterns.
pub fn matchesWastResults(expected: []const WastRetCore, actual: []const WastArgCore): bool {
    if (expected.len != actual.len) return false;
    let i: usize = 0;
    while (i < expected.len) {
        if (!matchesWastRetCore(&expected[i], &actual[i])) return false;
        i += 1;
    }
    return true;
}
