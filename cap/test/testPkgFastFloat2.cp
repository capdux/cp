// cap/test/testPkgFastFloat2.cp — Tests for fast-float2 package
import {
    parse,
    parsePartial,
    parseF32,
    parseF64,
    parsePartialF32,
    parsePartialF64,
    parseNumber,
    parseDecimal,
    computeFloat,
    fullMultiplication,
    F32_SPEC,
    F64_SPEC,
} from "fast-float2";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn approxEqF64(a: f64, b: f64, tol: f64): bool {
    const d = if (a > b) a - b else b - a;
    return d <= tol;
}

fn approxEqF32(a: f32, b: f32, tol: f32): bool {
    const d = if (a > b) a - b else b - a;
    return d <= tol;
}

pub fn main(): !void {
    // 1. Basic f64 & f32 parsing (fast path + disguised fast path)
    const r1 = parseF64("3.141592653589793");
    assertTrue(r1.ok);
    assertTrue(approxEqF64(r1.value, 3.141592653589793, 1e-15));

    const r2 = parseF32("1.23e-02");
    assertTrue(r2.ok);
    assertTrue(approxEqF32(r2.value, 0.0123, 1e-7));

    const r3 = parse("-0.0");
    assertTrue(r3.ok);
    const neg_zero_bits: u64 = @bitCast(r3.value);
    assertTrue(neg_zero_bits == 0x8000_0000_0000_0000);

    // 2. Partial parsing
    const p1 = parsePartialF32("1.23e-02foo");
    assertTrue(p1.ok);
    assertTrue(p1.consumed == 8);
    assertTrue(approxEqF32(p1.value, 0.0123, 1e-7));

    const p2 = parsePartial("42.5e2bar");
    assertTrue(p2.ok);
    assertTrue(p2.consumed == 6);
    assertTrue(p2.value == 4250.0);

    // 3. Eisel-Lemire & extreme exponents
    const big = parseF64("1.7976931348623157e308");
    assertTrue(big.ok);
    assertTrue(big.value == 1.7976931348623157e308);

    const tiny = parseF64("2.2250738585072014e-308");
    assertTrue(tiny.ok);
    assertTrue(approxEqF64(tiny.value, 2.2250738585072014e-308, 1e-322));

    const sub = parseF64("5e-324");
    assertTrue(sub.ok);
    const sub_bits: u64 = @bitCast(sub.value);
    assertTrue(sub_bits == 1);

    const ovf = parseF64("1e400");
    assertTrue(ovf.ok && std.math.isInf(ovf.value) && ovf.value > 0.0);

    const udf = parseF64("1e-400");
    assertTrue(udf.ok && udf.value == 0.0);

    // 4. Long mantissa exact decimal fallback (many digits)
    const long_num = parseF64("1.000000000000000000000000000000000000000000001");
    assertTrue(long_num.ok);
    assertTrue(long_num.value == 1.0);

    const exact_mid = parseF64("9007199254740993.0");
    assertTrue(exact_mid.ok);
    assertTrue(exact_mid.value == 9007199254740992.0);

    // 5. Inf and NaN handling (case-insensitive)
    const inf1 = parseF64("inf");
    assertTrue(inf1.ok && std.math.isInf(inf1.value) && inf1.value > 0.0);

    const inf2 = parseF64("-Infinity");
    assertTrue(inf2.ok && std.math.isInf(inf2.value) && inf2.value < 0.0);

    const nan1 = parseF64("NaN");
    assertTrue(nan1.ok && std.math.isNan(nan1.value));

    const nan2 = parseF32("+nAn");
    assertTrue(nan2.ok && std.math.isNan(nan2.value));

    // 6. Invalid inputs
    assertTrue(!parseF64("").ok);
    assertTrue(!parseF64("abc").ok);
    assertTrue(!parseF64("1.23abc").ok);
    assertTrue(!parseF64("+").ok);
    assertTrue(!parseF64("-").ok);
    assertTrue(!parseF64(".").ok);
    assertTrue(!parsePartialF64("xyz").ok);

    // 7. Internal helpers sanity check
    const prod = fullMultiplication(1 << 32, 1 << 32);
    assertTrue(prod.lo == 0 && prod.hi == 1);
    const pn = parseNumber("123.45e6");
    assertTrue(pn != null);
    assertTrue(pn.?.consumed == 8);
    const dec_val = parseDecimal("123.45");
    assertTrue(dec_val.num_digits == 5 && dec_val.decimal_point == 3);
    const am = computeFloat(F64_SPEC, 0, 1);
    assertTrue(am.power2 == 1023 && am.mantissa == 0);
    const am32 = computeFloat(F32_SPEC, 0, 1);
    assertTrue(am32.power2 == 127 && am32.mantissa == 0);

    std.debug.print("testPkgFastFloat2: ALL PASS\n", .{});
}
