// packages/simba/src/simd/rand_impl.cp — Deterministic PRNG & SIMD distribution sampling helpers.
// Ported from Rust `simba` 0.10.2 (`src/simd/rand_impl.rs`).

import {
    TWO_PI_F64,
    realLnF64,
    realSqrtF64,
    realCosF64,
    realSinF64,
} from "../scalar/real.cp";
import { SimdBool2, SimdBool4, SimdBool8 } from "./simd_bool.cp";
import {
    AutoF32x2,
    AutoF32x4,
    AutoF32x8,
    AutoF64x2,
    AutoF64x4,
    AutoI32x4,
    AutoU32x4,
} from "./auto_simd.cp";
import { WideF32x4, WideF32x8, WideF64x2, WideF64x4 } from "./wide_simd.cp";
import {
    PortableF32x2,
    PortableF32x4,
    PortableF32x8,
    PortableF32x16,
    PortableF64x2,
    PortableF64x4,
    PortableF64x8,
} from "./portable_simd.cp";

// ============================================================================
// Deterministic SplitMix64 + Xoshiro256** PRNG
// ============================================================================

fn splitMix64Next(state: *u64): u64 {
    state.* = state.* +% 0x9e3779b97f4a7c15;
    let z: u64 = state.*;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}

fn rotl64(x: u64, k: u6): u64 {
    const rshift: u6 = @truncate(64 - (k as u7));
    return (x << k) | (x >> rshift);
}

pub struct SimdRng {
    pub s: [4]u64,

    pub static fn fromSeed(seed: u64): SimdRng {
        let st: u64 = seed;
        return SimdRng {
            s: [
                splitMix64Next(&st),
                splitMix64Next(&st),
                splitMix64Next(&st),
                splitMix64Next(&st),
            ],
        };
    }

    pub fn nextU64(*_): u64 {
        const result: u64 = rotl64(_.s[1] *% 5, 7) *% 9;
        const t: u64 = _.s[1] << 17;
        _.s[2] = _.s[2] ^ _.s[0];
        _.s[3] = _.s[3] ^ _.s[1];
        _.s[1] = _.s[1] ^ _.s[2];
        _.s[0] = _.s[0] ^ _.s[3];
        _.s[2] = _.s[2] ^ t;
        _.s[3] = rotl64(_.s[3], 45);
        return result;
    }

    pub fn nextU32(*_): u32 {
        return (_.nextU64() >> 32) as u32;
    }

    pub fn nextI32(*_): i32 {
        return @bitCast(_.nextU32());
    }

    pub fn nextBool(*_): bool {
        return (_.nextU64() & 1) != 0;
    }

    /// Standard uniform f64 in `[0.0, 1.0)`.
    pub fn nextStandardF64(*_): f64 {
        const bits: u64 = _.nextU64() >> 11;
        return (bits as f64) * (1.0 / 9007199254740992.0);
    }

    /// Standard uniform f32 in `[0.0, 1.0)`.
    pub fn nextStandardF32(*_): f32 {
        const bits: u32 = _.nextU32() >> 8;
        return (bits as f32) * (1.0 / 16777216.0);
    }

    /// Uniform f64 in `[low, high)`.
    pub fn uniformF64(*_, low: f64, high: f64): f64 {
        return low + _.nextStandardF64() * (high - low);
    }

    /// Uniform f32 in `[low, high)`.
    pub fn uniformF32(*_, low: f32, high: f32): f32 {
        return low + _.nextStandardF32() * (high - low);
    }

    /// Standard normal `N(0, 1)` via Box-Muller transform.
    pub fn nextStandardNormalF64(*_): f64 {
        let r1: f64 = _.nextStandardF64();
        if (r1 < 1.0e-15) {
            r1 = 1.0e-15;
        }
        const r2: f64 = _.nextStandardF64();
        return realSqrtF64(-2.0 * realLnF64(r1)) * realCosF64(TWO_PI_F64 * r2);
    }

    /// Standard normal pair `N(0, 1)` via Box-Muller transform.
    pub fn nextStandardNormalPairF64(*_): [2]f64 {
        let r1: f64 = _.nextStandardF64();
        if (r1 < 1.0e-15) {
            r1 = 1.0e-15;
        }
        const r2: f64 = _.nextStandardF64();
        const r: f64 = realSqrtF64(-2.0 * realLnF64(r1));
        const theta: f64 = TWO_PI_F64 * r2;
        return [r * realCosF64(theta), r * realSinF64(theta)];
    }

    // ------------------------------------------------------------------------
    // AutoSimd StandardUniform & Uniform & Normal Samplers
    // ------------------------------------------------------------------------

    pub fn sampleAutoF32x2(*_): AutoF32x2 {
        return AutoF32x2.new(_.nextStandardF32(), _.nextStandardF32());
    }

    pub fn sampleAutoF32x4(*_): AutoF32x4 {
        return AutoF32x4.new(
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
        );
    }

    pub fn sampleAutoF32x4Range(*_, low: f32, high: f32): AutoF32x4 {
        return AutoF32x4.new(
            _.uniformF32(low, high),
            _.uniformF32(low, high),
            _.uniformF32(low, high),
            _.uniformF32(low, high),
        );
    }

    pub fn sampleAutoF32x8(*_): AutoF32x8 {
        let arr: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { arr[i] = _.nextStandardF32(); i += 1; }
        return AutoF32x8.fromArray(arr);
    }

    pub fn sampleAutoF64x2(*_): AutoF64x2 {
        return AutoF64x2.new(_.nextStandardF64(), _.nextStandardF64());
    }

    pub fn sampleAutoF64x4(*_): AutoF64x4 {
        return AutoF64x4.new(
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
        );
    }

    pub fn sampleAutoF64x4Normal(*_): AutoF64x4 {
        const p0: [2]f64 = _.nextStandardNormalPairF64();
        const p1: [2]f64 = _.nextStandardNormalPairF64();
        return AutoF64x4.new(p0[0], p0[1], p1[0], p1[1]);
    }

    pub fn sampleAutoI32x4(*_): AutoI32x4 {
        return AutoI32x4.new(_.nextI32(), _.nextI32(), _.nextI32(), _.nextI32());
    }

    pub fn sampleAutoU32x4(*_): AutoU32x4 {
        return AutoU32x4.new(_.nextU32(), _.nextU32(), _.nextU32(), _.nextU32());
    }

    pub fn sampleSimdBool2(*_): SimdBool2 {
        return SimdBool2.new(_.nextBool(), _.nextBool());
    }

    pub fn sampleSimdBool4(*_): SimdBool4 {
        return SimdBool4.new(_.nextBool(), _.nextBool(), _.nextBool(), _.nextBool());
    }

    pub fn sampleSimdBool8(*_): SimdBool8 {
        let arr: [8]bool = undefined;
        let i: usize = 0;
        while (i < 8) { arr[i] = _.nextBool(); i += 1; }
        return SimdBool8.fromArray(arr);
    }

    // ------------------------------------------------------------------------
    // WideSimd Samplers
    // ------------------------------------------------------------------------

    pub fn sampleWideF32x4(*_): WideF32x4 {
        return WideF32x4.new(
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
        );
    }

    pub fn sampleWideF32x4Range(*_, low: f32, high: f32): WideF32x4 {
        return WideF32x4.new(
            _.uniformF32(low, high),
            _.uniformF32(low, high),
            _.uniformF32(low, high),
            _.uniformF32(low, high),
        );
    }

    pub fn sampleWideF32x8(*_): WideF32x8 {
        let arr: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { arr[i] = _.nextStandardF32(); i += 1; }
        return WideF32x8.fromArray(arr);
    }

    pub fn sampleWideF64x2(*_): WideF64x2 {
        return WideF64x2.new(_.nextStandardF64(), _.nextStandardF64());
    }

    pub fn sampleWideF64x4(*_): WideF64x4 {
        return WideF64x4.new(
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
        );
    }

    pub fn sampleWideF64x4Normal(*_): WideF64x4 {
        const p0: [2]f64 = _.nextStandardNormalPairF64();
        const p1: [2]f64 = _.nextStandardNormalPairF64();
        return WideF64x4.new(p0[0], p0[1], p1[0], p1[1]);
    }

    // ------------------------------------------------------------------------
    // PortableSimd Samplers
    // ------------------------------------------------------------------------

    pub fn samplePortableF32x2(*_): PortableF32x2 {
        return PortableF32x2.new(_.nextStandardF32(), _.nextStandardF32());
    }

    pub fn samplePortableF32x4(*_): PortableF32x4 {
        return PortableF32x4.new(
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
            _.nextStandardF32(),
        );
    }

    pub fn samplePortableF32x8(*_): PortableF32x8 {
        let arr: [8]f32 = undefined;
        let i: usize = 0;
        while (i < 8) { arr[i] = _.nextStandardF32(); i += 1; }
        return PortableF32x8.fromArray(arr);
    }

    pub fn samplePortableF32x16(*_): PortableF32x16 {
        let arr: [16]f32 = undefined;
        let i: usize = 0;
        while (i < 16) { arr[i] = _.nextStandardF32(); i += 1; }
        return PortableF32x16.fromArray(arr);
    }

    pub fn samplePortableF64x2(*_): PortableF64x2 {
        return PortableF64x2.new(_.nextStandardF64(), _.nextStandardF64());
    }

    pub fn samplePortableF64x4(*_): PortableF64x4 {
        return PortableF64x4.new(
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
            _.nextStandardF64(),
        );
    }

    pub fn samplePortableF64x8(*_): PortableF64x8 {
        let arr: [8]f64 = undefined;
        let i: usize = 0;
        while (i < 8) { arr[i] = _.nextStandardF64(); i += 1; }
        return PortableF64x8.fromArray(arr);
    }
}
