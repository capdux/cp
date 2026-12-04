// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// IEEE 754-2008 binary16 & Google Brain Float 16 conformance verification suite.
// Ported from the `#[cfg(test)] mod test` suites of `leading_zeros.rs`, `binary16.rs`,
// `bfloat.rs`, `slice.rs`, `vec.rs`, and `rand_distr.rs`.

import {
    FpCategory,
    Ordering,
    f32_to_bits,
    bits_to_f32,
    f64_to_bits,
    bits_to_f64,
    leading_zeros_u16,
    leading_zeros_u16_fallback,
} from "./leading_zeros.cp";
import {
    f32_to_f16,
    f64_to_f16,
    f16_to_f32,
    f16_to_f64,
    f32x4_to_f16x4,
    f16x4_to_f32x4,
    f32x8_to_f16x8,
    f16x8_to_f32x8,
    f32_to_f16_slice,
    f16_to_f32_slice,
    add_f16,
    subtract_f16,
    multiply_f16,
    divide_f16,
} from "./binary16_convert.cp";
import { F16 } from "./binary16.cp";
import {
    f32_to_bf16,
    f64_to_bf16,
    bf16_to_f32,
    bf16_to_f64,
    f32_to_bf16_slice,
    bf16_to_f32_slice,
} from "./bfloat_convert.cp";
import { Bf16 } from "./bfloat.cp";
import {
    F16Slice,
    Bf16Slice,
    U16BitsSlice,
    F16Vec,
    Bf16Vec,
    U16BitsVec,
} from "./slice.cp";
import {
    f16_floor,
    f16_ceil,
    f16_round,
    f16_trunc,
    f16_sqrt,
    f16_abs,
    f16_powi,
    f16_as_i32,
    f16_from_as_i32,
    f16_as_bf16,
} from "./num_traits_f16.cp";
import {
    bf16_floor,
    bf16_ceil,
    bf16_round,
    bf16_trunc,
    bf16_sqrt,
    bf16_abs,
    bf16_powi,
    bf16_as_i32,
    bf16_from_as_i32,
    bf16_as_f16,
} from "./num_traits_bf16.cp";
import {
    HalfRng,
    Float16Sampler,
    BFloat16Sampler,
    sample_f16_standard_uniform,
    sample_f16_standard_normal,
    sample_f16_exp1,
    sample_bf16_standard_uniform,
    sample_bf16_standard_normal,
    sample_bf16_exp1,
} from "./rand_distr.cp";
import {
    ArchivedF16,
    ArchivedBf16,
    ArbitraryCursor,
    f16_fmt_display,
    bf16_fmt_display,
    f16_slice_to_le_bytes,
    le_bytes_to_f16_slice,
    bf16_slice_to_le_bytes,
    le_bytes_to_bf16_slice,
} from "./serde_codec.cp";

/// Summary report returned by conformance verification checks.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConformanceReport {
    /// Total number of assertions passed.
    pub passed: u32,
    /// Total number of assertions failed.
    pub failed: u32,
    /// Identifier of the first failed check (0 if all passed).
    pub first_failure_code: u32,

    /// Construct an empty passing report.
    pub static fn ok(): ConformanceReport {
        return ConformanceReport {
            passed: 0,
            failed: 0,
            first_failure_code: 0,
        };
    }

    /// Record a single boolean assertion with an error code.
    pub fn check(*_, cond: bool, code: u32) {
        if (cond) {
            _.passed += 1;
        } else {
            _.failed += 1;
            if (_.first_failure_code == 0) {
                _.first_failure_code = code;
            }
        }
    }

    /// Merge another report into `self`.
    pub fn merge(*_, other: ConformanceReport) {
        _.passed += other.passed;
        _.failed += other.failed;
        if (_.first_failure_code == 0 && other.first_failure_code != 0) {
            _.first_failure_code = other.first_failure_code;
        }
    }

    /// Return `true` if zero failures were recorded.
    pub fn is_ok(): bool {
        return _.failed == 0;
    }
}

/// Verify `leading_zeros_u16_fallback` matches hardware `leading_zeros_u16` across test vectors.
///
/// Mirrors `half/src/leading_zeros.rs::test::leading_zeros_u16_fallback`.
pub fn verify_leading_zeros(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();
    const samples: [8]u16 = [0, 1, 44, 97, 304, 1179, 23571, 0xFFFF];
    let i: usize = 0;
    while (i < 8) {
        const x: u16 = samples[i];
        r.check(leading_zeros_u16_fallback(x) == leading_zeros_u16(x), 100 + (i as u32));
        i += 1;
    }
    return r;
}

/// Verify IEEE 754-2008 binary16 (`F16`) constants, bit layouts, byte encodings, and classification.
///
/// Mirrors `half/src/binary16.rs::test`.
pub fn verify_f16_constants_and_classification(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();
    r.check(F16.ZERO.to_bits() == 0x0000, 200);
    r.check(F16.NEG_ZERO.to_bits() == 0x8000, 201);
    r.check(F16.ONE.to_bits() == 0x3C00, 202);
    r.check(F16.NEG_ONE.to_bits() == 0xBC00, 203);
    r.check(F16.MAX.to_bits() == 0x7BFF, 204);
    r.check(F16.MIN.to_bits() == 0xFBFF, 205);
    r.check(F16.INFINITY.to_bits() == 0x7C00, 206);
    r.check(F16.NEG_INFINITY.to_bits() == 0xFC00, 207);
    r.check(F16.NAN.is_nan(), 208);
    r.check(!F16.INFINITY.is_nan(), 209);
    r.check(F16.INFINITY.is_infinite(), 210);
    r.check(F16.NEG_INFINITY.is_infinite(), 211);
    r.check(!F16.MAX.is_infinite(), 212);
    r.check(F16.MAX.is_finite(), 213);
    r.check(!F16.INFINITY.is_finite(), 214);
    r.check(!F16.NAN.is_finite(), 215);
    r.check(F16.ONE.is_normal(), 216);
    r.check(!F16.ZERO.is_normal(), 217);
    r.check(!F16.MIN_POSITIVE_SUBNORMAL.is_normal(), 218);
    r.check(F16.MIN_POSITIVE_SUBNORMAL.is_subnormal(), 219);
    r.check(F16.MAX_SUBNORMAL.is_subnormal(), 220);

    // Classification categories
    r.check(F16.ZERO.classify() == FpCategory.Zero, 221);
    r.check(F16.NEG_ZERO.classify() == FpCategory.Zero, 222);
    r.check(F16.MIN_POSITIVE_SUBNORMAL.classify() == FpCategory.Subnormal, 223);
    r.check(F16.ONE.classify() == FpCategory.Normal, 224);
    r.check(F16.INFINITY.classify() == FpCategory.Infinite, 225);
    r.check(F16.NAN.classify() == FpCategory.Nan, 226);

    // Sign predicates and copysign
    r.check(F16.ZERO.is_sign_positive(), 227);
    r.check(F16.NEG_ZERO.is_sign_negative(), 228);
    r.check(F16.ONE.signum().eq(F16.ONE), 229);
    r.check(F16.NEG_INFINITY.signum().eq(F16.NEG_ONE), 230);
    r.check(F16.NAN.signum().is_nan(), 231);
    r.check(F16.ONE.copysign(F16.NEG_ONE).eq(F16.NEG_ONE), 232);
    r.check(F16.NEG_ONE.copysign(F16.ONE).eq(F16.ONE), 233);

    // Byte order round-trips
    const sample: F16 = F16.from_bits(0x3C48);
    r.check(F16.from_le_bytes(sample.to_le_bytes()).to_bits() == 0x3C48, 234);
    r.check(F16.from_be_bytes(sample.to_be_bytes()).to_bits() == 0x3C48, 235);
    r.check(F16.from_ne_bytes(sample.to_ne_bytes()).to_bits() == 0x3C48, 236);
    const le: [2]u8 = sample.to_le_bytes();
    const be: [2]u8 = sample.to_be_bytes();
    r.check(le[0] == 0x48 && le[1] == 0x3C, 237);
    r.check(be[0] == 0x3C && be[1] == 0x48, 238);
    return r;
}

/// Verify IEEE 754-2008 binary16 `f32`/`f64` conversions, subnormals, overflow, and RTNE rounding.
pub fn verify_f16_conversions(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();

    // Exact bit vectors
    r.check(F16.from_f32(0.0).to_bits() == 0x0000, 300);
    r.check(F16.from_f32(bits_to_f32(0x80000000)).to_bits() == 0x8000, 301);
    r.check(F16.from_f32(1.0).to_bits() == 0x3C00, 302);
    r.check(F16.from_f32(-2.0).to_bits() == 0xC000, 303);
    r.check(F16.from_f32(65504.0).to_bits() == 0x7BFF, 304);
    r.check(F16.from_f32(65520.0).to_bits() == 0x7C00, 305); // overflow -> +Inf
    r.check(F16.from_f32(-65520.0).to_bits() == 0xFC00, 306); // overflow -> -Inf
    r.check(F16.from_f32(std.math.inf(f32)).to_bits() == 0x7C00, 307);
    r.check(F16.from_f32(-std.math.inf(f32)).to_bits() == 0xFC00, 308);
    r.check(F16.from_f32(std.math.nan(f32)).is_nan(), 309);

    // f64 round-trips
    r.check(F16.from_f64(0.0).to_bits() == 0x0000, 310);
    r.check(F16.from_f64(1.0).to_bits() == 0x3C00, 311);
    r.check(F16.from_f64(-2.0).to_bits() == 0xC000, 312);
    r.check(F16.from_f64(65504.0).to_bits() == 0x7BFF, 313);
    r.check(F16.from_f64(65520.0).to_bits() == 0x7C00, 314);
    r.check(F16.from_bits(0x3C00).to_f64() == 1.0, 315);
    r.check(F16.from_bits(0xC000).to_f64() == -2.0, 316);
    r.check(F16.from_bits(0x7BFF).to_f64() == 65504.0, 317);

    // Subnormal f16 -> f32 -> f16 exact round-trip
    const sub_bits: u16 = 0x0001;
    const sub_f32: f32 = f16_to_f32(sub_bits);
    r.check(f32_to_f16(sub_f32) == sub_bits, 318);
    const sub_f64: f64 = f16_to_f64(sub_bits);
    r.check(f64_to_f16(sub_f64) == sub_bits, 319);

    // 4-wide and 8-wide vectorized round-trips
    const v4: [4]f32 = [1.0, -2.0, 3.5, 65504.0];
    const h4: [4]u16 = f32x4_to_f16x4(v4);
    const back4: [4]f32 = f16x4_to_f32x4(h4);
    r.check(back4[0] == 1.0 && back4[1] == -2.0 && back4[2] == 3.5 && back4[3] == 65504.0, 320);

    const v8: [8]f32 = [0.0, 0.5, 1.0, 1.5, 2.0, -4.0, 8.0, 16.0];
    const h8: [8]u16 = f32x8_to_f16x8(v8);
    const back8: [8]f32 = f16x8_to_f32x8(h8);
    r.check(back8[0] == 0.0 && back8[2] == 1.0 && back8[5] == -4.0 && back8[7] == 16.0, 321);

    // i8 / u8 lossless conversions
    r.check(F16.from_i8(-42).to_f32() == -42.0, 322);
    r.check(F16.from_u8(200).to_f32() == 200.0, 323);
    return r;
}

/// Verify `F16` partial ordering, `total_cmp`, `min`/`max`/`clamp`, arithmetic, and `num_traits`.
pub fn verify_f16_ordering_and_math(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();

    // PartialEq: +0 == -0, NaN != NaN
    r.check(F16.ZERO.eq(F16.NEG_ZERO), 400);
    r.check(!F16.NAN.eq(F16.NAN), 401);
    r.check(F16.NEG_ONE.lt(F16.ZERO), 402);
    r.check(F16.ZERO.lt(F16.ONE), 403);
    r.check(!F16.ZERO.lt(F16.NEG_ZERO), 404);
    r.check(F16.ZERO.le(F16.NEG_ZERO), 405);
    r.check(F16.ONE.gt(F16.NEG_ONE), 406);
    r.check(!F16.NAN.lt(F16.ONE) && !F16.NAN.gt(F16.ONE), 407);

    // IEEE 754 total_cmp strict total order
    r.check(F16.NEG_INFINITY.total_cmp(F16.NEG_ONE) == Ordering.Less, 408);
    r.check(F16.NEG_ONE.total_cmp(F16.NEG_ZERO) == Ordering.Less, 409);
    r.check(F16.NEG_ZERO.total_cmp(F16.ZERO) == Ordering.Less, 410);
    r.check(F16.ZERO.total_cmp(F16.MIN_POSITIVE_SUBNORMAL) == Ordering.Less, 411);
    r.check(F16.MIN_POSITIVE_SUBNORMAL.total_cmp(F16.ONE) == Ordering.Less, 412);
    r.check(F16.ONE.total_cmp(F16.INFINITY) == Ordering.Less, 413);
    r.check(F16.INFINITY.total_cmp(F16.NAN) == Ordering.Less, 414);

    // min / max / clamp
    const two: F16 = F16.from_f32(2.0);
    const neg_two: F16 = F16.from_f32(-2.0);
    r.check(F16.ONE.max(two).eq(two), 415);
    r.check(F16.ONE.min(two).eq(F16.ONE), 416);
    r.check(F16.NAN.max(F16.ONE).eq(F16.ONE), 417);
    r.check(F16.from_f32(-3.0).clamp(neg_two, F16.ONE).eq(neg_two), 418);
    r.check(F16.from_f32(5.0).clamp(neg_two, F16.ONE).eq(F16.ONE), 419);

    // Arithmetic
    r.check(F16.ONE.add(two).to_f32() == 3.0, 420);
    r.check(two.sub(F16.ONE).to_f32() == 1.0, 421);
    r.check(two.mul(F16.from_f32(3.0)).to_f32() == 6.0, 422);
    r.check(F16.from_f32(6.0).div(two).to_f32() == 3.0, 423);
    r.check(add_f16(F16.ONE.bits, F16.ONE.bits) == two.bits, 424);
    r.check(subtract_f16(two.bits, F16.ONE.bits) == F16.ONE.bits, 425);
    r.check(multiply_f16(two.bits, two.bits) == F16.from_f32(4.0).bits, 426);
    r.check(divide_f16(F16.from_f32(4.0).bits, two.bits) == two.bits, 427);

    // num_traits math & AsPrimitive
    r.check(f16_floor(F16.from_f32(2.75)).to_f32() == 2.0, 428);
    r.check(f16_ceil(F16.from_f32(2.25)).to_f32() == 3.0, 429);
    r.check(f16_round(F16.from_f32(2.5)).to_f32() == 3.0, 430);
    r.check(f16_trunc(F16.from_f32(-2.75)).to_f32() == -2.0, 431);
    r.check(f16_sqrt(F16.from_f32(9.0)).to_f32() == 3.0, 432);
    r.check(f16_abs(F16.from_f32(-4.0)).to_f32() == 4.0, 433);
    r.check(f16_powi(two, 4).to_f32() == 16.0, 434);
    r.check(f16_as_i32(F16.from_f32(42.0)) == 42, 435);
    r.check(f16_from_as_i32(-15).to_f32() == -15.0, 436);
    r.check(f16_as_bf16(F16.ONE).eq(Bf16.ONE), 437);
    return r;
}

/// Verify Google Brain Float 16 (`Bf16`) constants, conversions, ordering, and math.
///
/// Mirrors `half/src/bfloat.rs::test`.
pub fn verify_bf16_suite(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();

    // Constants & classification
    r.check(Bf16.ZERO.to_bits() == 0x0000, 500);
    r.check(Bf16.NEG_ZERO.to_bits() == 0x8000, 501);
    r.check(Bf16.ONE.to_bits() == 0x3F80, 502);
    r.check(Bf16.NEG_ONE.to_bits() == 0xBF80, 503);
    r.check(Bf16.MAX.to_bits() == 0x7F7F, 504);
    r.check(Bf16.MIN.to_bits() == 0xFF7F, 505);
    r.check(Bf16.INFINITY.to_bits() == 0x7F80, 506);
    r.check(Bf16.NEG_INFINITY.to_bits() == 0xFF80, 507);
    r.check(Bf16.NAN.is_nan(), 508);
    r.check(Bf16.INFINITY.is_infinite(), 509);
    r.check(Bf16.ONE.is_normal(), 510);
    r.check(Bf16.MIN_POSITIVE_SUBNORMAL.is_subnormal(), 511);
    r.check(Bf16.ZERO.classify() == FpCategory.Zero, 512);
    r.check(Bf16.ONE.classify() == FpCategory.Normal, 513);

    // f32 / f64 conversions
    r.check(Bf16.from_f32(1.0).to_bits() == 0x3F80, 514);
    r.check(Bf16.from_f32(-2.0).to_bits() == 0xC000, 515);
    r.check(Bf16.from_f32(3.14159265).to_bits() == 0x4049, 516);
    r.check(Bf16.from_f64(1.0).to_bits() == 0x3F80, 517);
    r.check(Bf16.from_f64(-2.0).to_bits() == 0xC000, 518);
    r.check(bf16_to_f32(0x3F80) == 1.0, 519);
    r.check(bf16_to_f64(0x3F80) == 1.0, 520);
    r.check(f32_to_bf16(bf16_to_f32(0x0001)) == 0x0001, 521);
    r.check(f64_to_bf16(bf16_to_f64(0x0001)) == 0x0001, 522);

    // PartialEq / total_cmp
    r.check(Bf16.ZERO.eq(Bf16.NEG_ZERO), 523);
    r.check(!Bf16.NAN.eq(Bf16.NAN), 524);
    r.check(Bf16.NEG_ZERO.total_cmp(Bf16.ZERO) == Ordering.Less, 525);
    r.check(Bf16.NEG_INFINITY.total_cmp(Bf16.INFINITY) == Ordering.Less, 526);

    // Arithmetic & num_traits
    const b2: Bf16 = Bf16.from_f32(2.0);
    r.check(Bf16.ONE.add(b2).to_f32() == 3.0, 527);
    r.check(b2.mul(Bf16.from_f32(4.0)).to_f32() == 8.0, 528);
    r.check(bf16_floor(Bf16.from_f32(2.75)).to_f32() == 2.0, 529);
    r.check(bf16_ceil(Bf16.from_f32(2.25)).to_f32() == 3.0, 530);
    r.check(bf16_round(Bf16.from_f32(2.5)).to_f32() == 3.0, 531);
    r.check(bf16_trunc(Bf16.from_f32(-2.75)).to_f32() == -2.0, 532);
    r.check(bf16_sqrt(Bf16.from_f32(9.0)).to_f32() == 3.0, 533);
    r.check(bf16_abs(Bf16.from_f32(-4.0)).to_f32() == 4.0, 534);
    r.check(bf16_powi(b2, 4).to_f32() == 16.0, 535);
    r.check(bf16_as_i32(Bf16.from_f32(16.0)) == 16, 536);
    r.check(bf16_from_as_i32(-8).to_f32() == -8.0, 537);
    r.check(bf16_as_f16(Bf16.ONE).eq(F16.ONE), 538);
    return r;
}

/// Verify slice/vec extensions, random distribution samplers, and serde/rkyv/bytemuck codecs.
///
/// Mirrors `slice.rs::test`, `vec.rs::test`, and `rand_distr.rs::tests`.
pub fn verify_extensions_and_codecs(): ConformanceReport {
    let r: ConformanceReport = ConformanceReport.ok();

    // Slice batch conversions
    const src_f32: [4]f32 = [1.0, 2.0, 3.0, 4.0];
    let f16_bits: [4]u16 = [0, 0, 0, 0];
    let out_f32: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    f32_to_f16_slice(src_f32[0..4], f16_bits[0..4]);
    f16_to_f32_slice(f16_bits[0..4], out_f32[0..4]);
    r.check(out_f32[0] == 1.0 && out_f32[1] == 2.0 && out_f32[2] == 3.0 && out_f32[3] == 4.0, 600);

    let bf16_bits: [4]u16 = [0, 0, 0, 0];
    f32_to_bf16_slice(src_f32[0..4], bf16_bits[0..4]);
    bf16_to_f32_slice(bf16_bits[0..4], out_f32[0..4]);
    r.check(out_f32[0] == 1.0 && out_f32[1] == 2.0 && out_f32[2] == 3.0 && out_f32[3] == 4.0, 601);

    // F16Slice / Bf16Slice / U16BitsSlice
    let f16_arr: [4]F16 = [F16.ZERO, F16.ZERO, F16.ZERO, F16.ZERO];
    let f16_sl: F16Slice = F16Slice.new(f16_arr[0..4]);
    r.check(f16_sl.convert_from_f32_slice(src_f32[0..4]) == 4, 602);
    r.check(f16_arr[0].to_f32() == 1.0 && f16_arr[3].to_f32() == 4.0, 603);

    let bf16_arr: [4]Bf16 = [Bf16.ZERO, Bf16.ZERO, Bf16.ZERO, Bf16.ZERO];
    let bf16_sl: Bf16Slice = Bf16Slice.new(bf16_arr[0..4]);
    r.check(bf16_sl.convert_from_f32_slice(src_f32[0..4]) == 4, 604);
    r.check(bf16_arr[0].to_f32() == 1.0 && bf16_arr[3].to_f32() == 4.0, 605);

    let bits_sl: U16BitsSlice = U16BitsSlice.new(f16_bits[0..4]);
    r.check(bits_sl.reinterpret_to_f16_slice(f16_arr[0..4]) == 4, 606);

    // Random distributions
    let rng: HalfRng = HalfRng.seed(123456789);
    const u_f16: F16 = sample_f16_standard_uniform(rng);
    r.check(u_f16.ge(F16.ZERO) && u_f16.lt(F16.ONE), 607);
    const n_f16: F16 = sample_f16_standard_normal(rng);
    r.check(n_f16.is_finite(), 608);
    const e_f16: F16 = sample_f16_exp1(rng);
    r.check(e_f16.ge(F16.ZERO), 609);

    const u_bf16: Bf16 = sample_bf16_standard_uniform(rng);
    r.check(u_bf16.ge(Bf16.ZERO) && u_bf16.lt(Bf16.ONE), 610);
    const n_bf16: Bf16 = sample_bf16_standard_normal(rng);
    r.check(n_bf16.is_finite(), 611);
    const e_bf16: Bf16 = sample_bf16_exp1(rng);
    r.check(e_bf16.ge(Bf16.ZERO), 612);

    if (s16 := Float16Sampler.new(F16.ZERO, F16.ONE)) {
        const sv: F16 = s16.sample(rng);
        r.check(sv.ge(F16.ZERO) && sv.lt(F16.ONE), 613);
    } else {
        r.check(false, 613);
    }
    if (sb16 := BFloat16Sampler.new(Bf16.ZERO, Bf16.ONE)) {
        const sv: Bf16 = sb16.sample(rng);
        r.check(sv.ge(Bf16.ZERO) && sv.lt(Bf16.ONE), 614);
    } else {
        r.check(false, 614);
    }

    // Archived / Arbitrary / Display / Byte-slice codecs
    const arch_f: ArchivedF16 = ArchivedF16.archive(F16.PI);
    r.check(arch_f.deserialize().to_bits() == F16.PI.to_bits(), 615);
    const arch_b: ArchivedBf16 = ArchivedBf16.archive(Bf16.PI);
    r.check(arch_b.deserialize().to_bits() == Bf16.PI.to_bits(), 616);

    const raw_bytes: [4]u8 = [0x00, 0x3C, 0x80, 0x3F];
    let cur: ArbitraryCursor = ArbitraryCursor.new(raw_bytes[0..4]);
    r.check(cur.next_f16().to_bits() == 0x3C00, 617);
    r.check(cur.next_bf16().to_bits() == 0x3F80, 618);

    let fmt_buf: [32]u8 = undefined;
    r.check(f16_fmt_display(F16.ONE, fmt_buf[0..32]) > 0, 619);
    r.check(bf16_fmt_display(Bf16.ONE, fmt_buf[0..32]) > 0, 620);

    let enc_bytes: [8]u8 = undefined;
    r.check(f16_slice_to_le_bytes(f16_arr[0..4], enc_bytes[0..8]) == 8, 621);
    r.check(le_bytes_to_f16_slice(enc_bytes[0..8], f16_arr[0..4]) == 4, 622);
    r.check(bf16_slice_to_le_bytes(bf16_arr[0..4], enc_bytes[0..8]) == 8, 623);
    r.check(le_bytes_to_bf16_slice(enc_bytes[0..8], bf16_arr[0..4]) == 4, 624);
    return r;
}

/// Run the entire IEEE 754-2008 binary16 & Google bfloat16 conformance suite.
pub fn run_all_conformance_checks(): ConformanceReport {
    let total: ConformanceReport = ConformanceReport.ok();
    total.merge(verify_leading_zeros());
    total.merge(verify_f16_constants_and_classification());
    total.merge(verify_f16_conversions());
    total.merge(verify_f16_ordering_and_math());
    total.merge(verify_bf16_suite());
    total.merge(verify_extensions_and_codecs());
    return total;
}
