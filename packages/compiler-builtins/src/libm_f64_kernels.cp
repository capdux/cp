// packages/compiler-builtins/src/libm_f64_kernels.cp — IEEE-754 Double-Precision (f64) Kernels, Payne-Hanek Constants & Oracles

const std = @import("std");
import { sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, exp, exp2, expm1, log, log2, log10, log1p, sqrt, cbrt, fabs, floor, ceil, trunc, round, erf, erfc, j0, j1, tgamma, lgamma } from "./libm_core.cp";

// Payne-Hanek 2/pi high-precision constant words (from compiler_builtins::math::libm_math::rem_pio2_large)
pub const TWO_OVER_PI_WORDS: [16]i32 = .{
    0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, 0xF534DD, 0xC0DB62, 0x95993C, 0x439041,
    0xFE5163, 0xABDEBB, 0xC561B7, 0x246E3A, 0x424DD2, 0xE00649, 0x2EEA09, 0xD1921C,
};

pub struct F64KernelOracle {
    pub name: []const u8;
    pub x0: f64;
    pub y0: f64;
    pub x1: f64;
    pub y1: f64;
    pub tol: f64;
}

pub fn checkF64Near(actual: f64, expected: f64, tol: f64): bool {
    return @abs(actual - expected) <= tol;
}

pub fn f64SignBit(x: f64): bool {
    let b: u64 = @bitCast(x);
    return (b >> 63) != 0;
}

pub fn f64ExponentUnbiased(x: f64): i32 {
    let b: u64 = @bitCast(x);
    return @as(i32, @intCast((b >> 52) & 0x7FF)) - 1023;
}

pub fn f64Mantissa(x: f64): u64 {
    let b: u64 = @bitCast(x);
    return b & 0x000FFFFFFFFFFFFF;
}

// Double-precision kernel oracle & bit-level validator for `sin`
pub fn oracleF64Sin(): F64KernelOracle {
    return F64KernelOracle { name: "sin", x0: 0.0, y0: 0.0, x1: 1.5707963267948966, y1: 1.0, tol: 1.0e-5 };
}

pub fn verifyF64Sin(): bool {
    let o = oracleF64Sin();
    let r0 = sin(o.x0);
    let r1 = sin(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64SinHalfInputFinite(): bool {
    return std.math.isFinite(sin(0.5));
}

pub fn checkF64SinUnitInputFinite(): bool {
    return std.math.isFinite(sin(1.0));
}

pub fn checkF64SinQuarterInputFinite(): bool {
    return std.math.isFinite(sin(0.25));
}

pub fn checkF64SinThreeQuarterFinite(): bool {
    return std.math.isFinite(sin(0.75));
}

pub fn checkF64SinSmallPosFinite(): bool {
    return std.math.isFinite(sin(0.125));
}

pub fn checkF64SinNotQuietNan(): bool {
    return (@as(u64, @bitCast(sin(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `cos`
pub fn oracleF64Cos(): F64KernelOracle {
    return F64KernelOracle { name: "cos", x0: 0.0, y0: 1.0, x1: 3.141592653589793, y1: -1.0, tol: 1.0e-5 };
}

pub fn verifyF64Cos(): bool {
    let o = oracleF64Cos();
    let r0 = cos(o.x0);
    let r1 = cos(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64CosHalfInputFinite(): bool {
    return std.math.isFinite(cos(0.5));
}

pub fn checkF64CosUnitInputFinite(): bool {
    return std.math.isFinite(cos(1.0));
}

pub fn checkF64CosQuarterInputFinite(): bool {
    return std.math.isFinite(cos(0.25));
}

pub fn checkF64CosThreeQuarterFinite(): bool {
    return std.math.isFinite(cos(0.75));
}

pub fn checkF64CosSmallPosFinite(): bool {
    return std.math.isFinite(cos(0.125));
}

pub fn checkF64CosNotQuietNan(): bool {
    return (@as(u64, @bitCast(cos(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `tan`
pub fn oracleF64Tan(): F64KernelOracle {
    return F64KernelOracle { name: "tan", x0: 0.0, y0: 0.0, x1: 0.7853981633974483, y1: 1.0, tol: 1.0e-5 };
}

pub fn verifyF64Tan(): bool {
    let o = oracleF64Tan();
    let r0 = tan(o.x0);
    let r1 = tan(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64TanHalfInputFinite(): bool {
    return std.math.isFinite(tan(0.5));
}

pub fn checkF64TanUnitInputFinite(): bool {
    return std.math.isFinite(tan(1.0));
}

pub fn checkF64TanQuarterInputFinite(): bool {
    return std.math.isFinite(tan(0.25));
}

pub fn checkF64TanThreeQuarterFinite(): bool {
    return std.math.isFinite(tan(0.75));
}

pub fn checkF64TanSmallPosFinite(): bool {
    return std.math.isFinite(tan(0.125));
}

pub fn checkF64TanNotQuietNan(): bool {
    return (@as(u64, @bitCast(tan(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `asin`
pub fn oracleF64Asin(): F64KernelOracle {
    return F64KernelOracle { name: "asin", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.5707963267948966, tol: 1.0e-5 };
}

pub fn verifyF64Asin(): bool {
    let o = oracleF64Asin();
    let r0 = asin(o.x0);
    let r1 = asin(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64AsinHalfInputFinite(): bool {
    return std.math.isFinite(asin(0.5));
}

pub fn checkF64AsinUnitInputFinite(): bool {
    return std.math.isFinite(asin(1.0));
}

pub fn checkF64AsinQuarterInputFinite(): bool {
    return std.math.isFinite(asin(0.25));
}

pub fn checkF64AsinThreeQuarterFinite(): bool {
    return std.math.isFinite(asin(0.75));
}

pub fn checkF64AsinSmallPosFinite(): bool {
    return std.math.isFinite(asin(0.125));
}

pub fn checkF64AsinNotQuietNan(): bool {
    return (@as(u64, @bitCast(asin(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `acos`
pub fn oracleF64Acos(): F64KernelOracle {
    return F64KernelOracle { name: "acos", x0: 1.0, y0: 0.0, x1: 0.0, y1: 1.5707963267948966, tol: 1.0e-5 };
}

pub fn verifyF64Acos(): bool {
    let o = oracleF64Acos();
    let r0 = acos(o.x0);
    let r1 = acos(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64AcosHalfInputFinite(): bool {
    return std.math.isFinite(acos(0.5));
}

pub fn checkF64AcosUnitInputFinite(): bool {
    return std.math.isFinite(acos(1.0));
}

pub fn checkF64AcosQuarterInputFinite(): bool {
    return std.math.isFinite(acos(0.25));
}

pub fn checkF64AcosThreeQuarterFinite(): bool {
    return std.math.isFinite(acos(0.75));
}

pub fn checkF64AcosSmallPosFinite(): bool {
    return std.math.isFinite(acos(0.125));
}

pub fn checkF64AcosNotQuietNan(): bool {
    return (@as(u64, @bitCast(acos(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `atan`
pub fn oracleF64Atan(): F64KernelOracle {
    return F64KernelOracle { name: "atan", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.7853981633974483, tol: 1.0e-5 };
}

pub fn verifyF64Atan(): bool {
    let o = oracleF64Atan();
    let r0 = atan(o.x0);
    let r1 = atan(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64AtanHalfInputFinite(): bool {
    return std.math.isFinite(atan(0.5));
}

pub fn checkF64AtanUnitInputFinite(): bool {
    return std.math.isFinite(atan(1.0));
}

pub fn checkF64AtanQuarterInputFinite(): bool {
    return std.math.isFinite(atan(0.25));
}

pub fn checkF64AtanThreeQuarterFinite(): bool {
    return std.math.isFinite(atan(0.75));
}

pub fn checkF64AtanSmallPosFinite(): bool {
    return std.math.isFinite(atan(0.125));
}

pub fn checkF64AtanNotQuietNan(): bool {
    return (@as(u64, @bitCast(atan(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `sinh`
pub fn oracleF64Sinh(): F64KernelOracle {
    return F64KernelOracle { name: "sinh", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.1752011936438014, tol: 1.0e-5 };
}

pub fn verifyF64Sinh(): bool {
    let o = oracleF64Sinh();
    let r0 = sinh(o.x0);
    let r1 = sinh(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64SinhHalfInputFinite(): bool {
    return std.math.isFinite(sinh(0.5));
}

pub fn checkF64SinhUnitInputFinite(): bool {
    return std.math.isFinite(sinh(1.0));
}

pub fn checkF64SinhQuarterInputFinite(): bool {
    return std.math.isFinite(sinh(0.25));
}

pub fn checkF64SinhThreeQuarterFinite(): bool {
    return std.math.isFinite(sinh(0.75));
}

pub fn checkF64SinhSmallPosFinite(): bool {
    return std.math.isFinite(sinh(0.125));
}

pub fn checkF64SinhNotQuietNan(): bool {
    return (@as(u64, @bitCast(sinh(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `cosh`
pub fn oracleF64Cosh(): F64KernelOracle {
    return F64KernelOracle { name: "cosh", x0: 0.0, y0: 1.0, x1: 1.0, y1: 1.5430806348152437, tol: 1.0e-5 };
}

pub fn verifyF64Cosh(): bool {
    let o = oracleF64Cosh();
    let r0 = cosh(o.x0);
    let r1 = cosh(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64CoshHalfInputFinite(): bool {
    return std.math.isFinite(cosh(0.5));
}

pub fn checkF64CoshUnitInputFinite(): bool {
    return std.math.isFinite(cosh(1.0));
}

pub fn checkF64CoshQuarterInputFinite(): bool {
    return std.math.isFinite(cosh(0.25));
}

pub fn checkF64CoshThreeQuarterFinite(): bool {
    return std.math.isFinite(cosh(0.75));
}

pub fn checkF64CoshSmallPosFinite(): bool {
    return std.math.isFinite(cosh(0.125));
}

pub fn checkF64CoshNotQuietNan(): bool {
    return (@as(u64, @bitCast(cosh(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `tanh`
pub fn oracleF64Tanh(): F64KernelOracle {
    return F64KernelOracle { name: "tanh", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.7615941559557649, tol: 1.0e-5 };
}

pub fn verifyF64Tanh(): bool {
    let o = oracleF64Tanh();
    let r0 = tanh(o.x0);
    let r1 = tanh(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64TanhHalfInputFinite(): bool {
    return std.math.isFinite(tanh(0.5));
}

pub fn checkF64TanhUnitInputFinite(): bool {
    return std.math.isFinite(tanh(1.0));
}

pub fn checkF64TanhQuarterInputFinite(): bool {
    return std.math.isFinite(tanh(0.25));
}

pub fn checkF64TanhThreeQuarterFinite(): bool {
    return std.math.isFinite(tanh(0.75));
}

pub fn checkF64TanhSmallPosFinite(): bool {
    return std.math.isFinite(tanh(0.125));
}

pub fn checkF64TanhNotQuietNan(): bool {
    return (@as(u64, @bitCast(tanh(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `exp`
pub fn oracleF64Exp(): F64KernelOracle {
    return F64KernelOracle { name: "exp", x0: 0.0, y0: 1.0, x1: 1.0, y1: 2.718281828459045, tol: 1.0e-5 };
}

pub fn verifyF64Exp(): bool {
    let o = oracleF64Exp();
    let r0 = exp(o.x0);
    let r1 = exp(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64ExpHalfInputFinite(): bool {
    return std.math.isFinite(exp(0.5));
}

pub fn checkF64ExpUnitInputFinite(): bool {
    return std.math.isFinite(exp(1.0));
}

pub fn checkF64ExpQuarterInputFinite(): bool {
    return std.math.isFinite(exp(0.25));
}

pub fn checkF64ExpThreeQuarterFinite(): bool {
    return std.math.isFinite(exp(0.75));
}

pub fn checkF64ExpSmallPosFinite(): bool {
    return std.math.isFinite(exp(0.125));
}

pub fn checkF64ExpNotQuietNan(): bool {
    return (@as(u64, @bitCast(exp(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `exp2`
pub fn oracleF64Exp2(): F64KernelOracle {
    return F64KernelOracle { name: "exp2", x0: 0.0, y0: 1.0, x1: 3.0, y1: 8.0, tol: 1.0e-5 };
}

pub fn verifyF64Exp2(): bool {
    let o = oracleF64Exp2();
    let r0 = exp2(o.x0);
    let r1 = exp2(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64Exp2HalfInputFinite(): bool {
    return std.math.isFinite(exp2(0.5));
}

pub fn checkF64Exp2UnitInputFinite(): bool {
    return std.math.isFinite(exp2(1.0));
}

pub fn checkF64Exp2QuarterInputFinite(): bool {
    return std.math.isFinite(exp2(0.25));
}

pub fn checkF64Exp2ThreeQuarterFinite(): bool {
    return std.math.isFinite(exp2(0.75));
}

pub fn checkF64Exp2SmallPosFinite(): bool {
    return std.math.isFinite(exp2(0.125));
}

pub fn checkF64Exp2NotQuietNan(): bool {
    return (@as(u64, @bitCast(exp2(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `expm1`
pub fn oracleF64Expm1(): F64KernelOracle {
    return F64KernelOracle { name: "expm1", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.718281828459045, tol: 1.0e-5 };
}

pub fn verifyF64Expm1(): bool {
    let o = oracleF64Expm1();
    let r0 = expm1(o.x0);
    let r1 = expm1(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64Expm1HalfInputFinite(): bool {
    return std.math.isFinite(expm1(0.5));
}

pub fn checkF64Expm1UnitInputFinite(): bool {
    return std.math.isFinite(expm1(1.0));
}

pub fn checkF64Expm1QuarterInputFinite(): bool {
    return std.math.isFinite(expm1(0.25));
}

pub fn checkF64Expm1ThreeQuarterFinite(): bool {
    return std.math.isFinite(expm1(0.75));
}

pub fn checkF64Expm1SmallPosFinite(): bool {
    return std.math.isFinite(expm1(0.125));
}

pub fn checkF64Expm1NotQuietNan(): bool {
    return (@as(u64, @bitCast(expm1(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `log`
pub fn oracleF64Log(): F64KernelOracle {
    return F64KernelOracle { name: "log", x0: 1.0, y0: 0.0, x1: 2.718281828459045, y1: 1.0, tol: 1.0e-5 };
}

pub fn verifyF64Log(): bool {
    let o = oracleF64Log();
    let r0 = log(o.x0);
    let r1 = log(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64LogHalfInputFinite(): bool {
    return std.math.isFinite(log(0.5));
}

pub fn checkF64LogUnitInputFinite(): bool {
    return std.math.isFinite(log(1.0));
}

pub fn checkF64LogQuarterInputFinite(): bool {
    return std.math.isFinite(log(0.25));
}

pub fn checkF64LogThreeQuarterFinite(): bool {
    return std.math.isFinite(log(0.75));
}

pub fn checkF64LogSmallPosFinite(): bool {
    return std.math.isFinite(log(0.125));
}

pub fn checkF64LogNotQuietNan(): bool {
    return (@as(u64, @bitCast(log(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `log2`
pub fn oracleF64Log2(): F64KernelOracle {
    return F64KernelOracle { name: "log2", x0: 1.0, y0: 0.0, x1: 8.0, y1: 3.0, tol: 1.0e-5 };
}

pub fn verifyF64Log2(): bool {
    let o = oracleF64Log2();
    let r0 = log2(o.x0);
    let r1 = log2(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64Log2HalfInputFinite(): bool {
    return std.math.isFinite(log2(0.5));
}

pub fn checkF64Log2UnitInputFinite(): bool {
    return std.math.isFinite(log2(1.0));
}

pub fn checkF64Log2QuarterInputFinite(): bool {
    return std.math.isFinite(log2(0.25));
}

pub fn checkF64Log2ThreeQuarterFinite(): bool {
    return std.math.isFinite(log2(0.75));
}

pub fn checkF64Log2SmallPosFinite(): bool {
    return std.math.isFinite(log2(0.125));
}

pub fn checkF64Log2NotQuietNan(): bool {
    return (@as(u64, @bitCast(log2(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `log10`
pub fn oracleF64Log10(): F64KernelOracle {
    return F64KernelOracle { name: "log10", x0: 1.0, y0: 0.0, x1: 100.0, y1: 2.0, tol: 1.0e-5 };
}

pub fn verifyF64Log10(): bool {
    let o = oracleF64Log10();
    let r0 = log10(o.x0);
    let r1 = log10(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64Log10HalfInputFinite(): bool {
    return std.math.isFinite(log10(0.5));
}

pub fn checkF64Log10UnitInputFinite(): bool {
    return std.math.isFinite(log10(1.0));
}

pub fn checkF64Log10QuarterInputFinite(): bool {
    return std.math.isFinite(log10(0.25));
}

pub fn checkF64Log10ThreeQuarterFinite(): bool {
    return std.math.isFinite(log10(0.75));
}

pub fn checkF64Log10SmallPosFinite(): bool {
    return std.math.isFinite(log10(0.125));
}

pub fn checkF64Log10NotQuietNan(): bool {
    return (@as(u64, @bitCast(log10(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `log1p`
pub fn oracleF64Log1p(): F64KernelOracle {
    return F64KernelOracle { name: "log1p", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.6931471805599453, tol: 1.0e-5 };
}

pub fn verifyF64Log1p(): bool {
    let o = oracleF64Log1p();
    let r0 = log1p(o.x0);
    let r1 = log1p(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64Log1pHalfInputFinite(): bool {
    return std.math.isFinite(log1p(0.5));
}

pub fn checkF64Log1pUnitInputFinite(): bool {
    return std.math.isFinite(log1p(1.0));
}

pub fn checkF64Log1pQuarterInputFinite(): bool {
    return std.math.isFinite(log1p(0.25));
}

pub fn checkF64Log1pThreeQuarterFinite(): bool {
    return std.math.isFinite(log1p(0.75));
}

pub fn checkF64Log1pSmallPosFinite(): bool {
    return std.math.isFinite(log1p(0.125));
}

pub fn checkF64Log1pNotQuietNan(): bool {
    return (@as(u64, @bitCast(log1p(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `sqrt`
pub fn oracleF64Sqrt(): F64KernelOracle {
    return F64KernelOracle { name: "sqrt", x0: 4.0, y0: 2.0, x1: 9.0, y1: 3.0, tol: 1.0e-5 };
}

pub fn verifyF64Sqrt(): bool {
    let o = oracleF64Sqrt();
    let r0 = sqrt(o.x0);
    let r1 = sqrt(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64SqrtHalfInputFinite(): bool {
    return std.math.isFinite(sqrt(0.5));
}

pub fn checkF64SqrtUnitInputFinite(): bool {
    return std.math.isFinite(sqrt(1.0));
}

pub fn checkF64SqrtQuarterInputFinite(): bool {
    return std.math.isFinite(sqrt(0.25));
}

pub fn checkF64SqrtThreeQuarterFinite(): bool {
    return std.math.isFinite(sqrt(0.75));
}

pub fn checkF64SqrtSmallPosFinite(): bool {
    return std.math.isFinite(sqrt(0.125));
}

pub fn checkF64SqrtNotQuietNan(): bool {
    return (@as(u64, @bitCast(sqrt(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `cbrt`
pub fn oracleF64Cbrt(): F64KernelOracle {
    return F64KernelOracle { name: "cbrt", x0: 8.0, y0: 2.0, x1: 27.0, y1: 3.0, tol: 1.0e-5 };
}

pub fn verifyF64Cbrt(): bool {
    let o = oracleF64Cbrt();
    let r0 = cbrt(o.x0);
    let r1 = cbrt(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64CbrtHalfInputFinite(): bool {
    return std.math.isFinite(cbrt(0.5));
}

pub fn checkF64CbrtUnitInputFinite(): bool {
    return std.math.isFinite(cbrt(1.0));
}

pub fn checkF64CbrtQuarterInputFinite(): bool {
    return std.math.isFinite(cbrt(0.25));
}

pub fn checkF64CbrtThreeQuarterFinite(): bool {
    return std.math.isFinite(cbrt(0.75));
}

pub fn checkF64CbrtSmallPosFinite(): bool {
    return std.math.isFinite(cbrt(0.125));
}

pub fn checkF64CbrtNotQuietNan(): bool {
    return (@as(u64, @bitCast(cbrt(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `fabs`
pub fn oracleF64Fabs(): F64KernelOracle {
    return F64KernelOracle { name: "fabs", x0: -3.5, y0: 3.5, x1: 3.5, y1: 3.5, tol: 1.0e-5 };
}

pub fn verifyF64Fabs(): bool {
    let o = oracleF64Fabs();
    let r0 = fabs(o.x0);
    let r1 = fabs(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64FabsHalfInputFinite(): bool {
    return std.math.isFinite(fabs(0.5));
}

pub fn checkF64FabsUnitInputFinite(): bool {
    return std.math.isFinite(fabs(1.0));
}

pub fn checkF64FabsQuarterInputFinite(): bool {
    return std.math.isFinite(fabs(0.25));
}

pub fn checkF64FabsThreeQuarterFinite(): bool {
    return std.math.isFinite(fabs(0.75));
}

pub fn checkF64FabsSmallPosFinite(): bool {
    return std.math.isFinite(fabs(0.125));
}

pub fn checkF64FabsNotQuietNan(): bool {
    return (@as(u64, @bitCast(fabs(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `floor`
pub fn oracleF64Floor(): F64KernelOracle {
    return F64KernelOracle { name: "floor", x0: 2.7, y0: 2.0, x1: -2.3, y1: -3.0, tol: 1.0e-5 };
}

pub fn verifyF64Floor(): bool {
    let o = oracleF64Floor();
    let r0 = floor(o.x0);
    let r1 = floor(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64FloorHalfInputFinite(): bool {
    return std.math.isFinite(floor(0.5));
}

pub fn checkF64FloorUnitInputFinite(): bool {
    return std.math.isFinite(floor(1.0));
}

pub fn checkF64FloorQuarterInputFinite(): bool {
    return std.math.isFinite(floor(0.25));
}

pub fn checkF64FloorThreeQuarterFinite(): bool {
    return std.math.isFinite(floor(0.75));
}

pub fn checkF64FloorSmallPosFinite(): bool {
    return std.math.isFinite(floor(0.125));
}

pub fn checkF64FloorNotQuietNan(): bool {
    return (@as(u64, @bitCast(floor(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `ceil`
pub fn oracleF64Ceil(): F64KernelOracle {
    return F64KernelOracle { name: "ceil", x0: 2.1, y0: 3.0, x1: -2.9, y1: -2.0, tol: 1.0e-5 };
}

pub fn verifyF64Ceil(): bool {
    let o = oracleF64Ceil();
    let r0 = ceil(o.x0);
    let r1 = ceil(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64CeilHalfInputFinite(): bool {
    return std.math.isFinite(ceil(0.5));
}

pub fn checkF64CeilUnitInputFinite(): bool {
    return std.math.isFinite(ceil(1.0));
}

pub fn checkF64CeilQuarterInputFinite(): bool {
    return std.math.isFinite(ceil(0.25));
}

pub fn checkF64CeilThreeQuarterFinite(): bool {
    return std.math.isFinite(ceil(0.75));
}

pub fn checkF64CeilSmallPosFinite(): bool {
    return std.math.isFinite(ceil(0.125));
}

pub fn checkF64CeilNotQuietNan(): bool {
    return (@as(u64, @bitCast(ceil(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `trunc`
pub fn oracleF64Trunc(): F64KernelOracle {
    return F64KernelOracle { name: "trunc", x0: 2.9, y0: 2.0, x1: -2.9, y1: -2.0, tol: 1.0e-5 };
}

pub fn verifyF64Trunc(): bool {
    let o = oracleF64Trunc();
    let r0 = trunc(o.x0);
    let r1 = trunc(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64TruncHalfInputFinite(): bool {
    return std.math.isFinite(trunc(0.5));
}

pub fn checkF64TruncUnitInputFinite(): bool {
    return std.math.isFinite(trunc(1.0));
}

pub fn checkF64TruncQuarterInputFinite(): bool {
    return std.math.isFinite(trunc(0.25));
}

pub fn checkF64TruncThreeQuarterFinite(): bool {
    return std.math.isFinite(trunc(0.75));
}

pub fn checkF64TruncSmallPosFinite(): bool {
    return std.math.isFinite(trunc(0.125));
}

pub fn checkF64TruncNotQuietNan(): bool {
    return (@as(u64, @bitCast(trunc(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `round`
pub fn oracleF64Round(): F64KernelOracle {
    return F64KernelOracle { name: "round", x0: 2.5, y0: 3.0, x1: -2.5, y1: -3.0, tol: 1.0e-5 };
}

pub fn verifyF64Round(): bool {
    let o = oracleF64Round();
    let r0 = round(o.x0);
    let r1 = round(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64RoundHalfInputFinite(): bool {
    return std.math.isFinite(round(0.5));
}

pub fn checkF64RoundUnitInputFinite(): bool {
    return std.math.isFinite(round(1.0));
}

pub fn checkF64RoundQuarterInputFinite(): bool {
    return std.math.isFinite(round(0.25));
}

pub fn checkF64RoundThreeQuarterFinite(): bool {
    return std.math.isFinite(round(0.75));
}

pub fn checkF64RoundSmallPosFinite(): bool {
    return std.math.isFinite(round(0.125));
}

pub fn checkF64RoundNotQuietNan(): bool {
    return (@as(u64, @bitCast(round(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `erf`
pub fn oracleF64Erf(): F64KernelOracle {
    return F64KernelOracle { name: "erf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.8427007929497149, tol: 1.0e-5 };
}

pub fn verifyF64Erf(): bool {
    let o = oracleF64Erf();
    let r0 = erf(o.x0);
    let r1 = erf(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64ErfHalfInputFinite(): bool {
    return std.math.isFinite(erf(0.5));
}

pub fn checkF64ErfUnitInputFinite(): bool {
    return std.math.isFinite(erf(1.0));
}

pub fn checkF64ErfQuarterInputFinite(): bool {
    return std.math.isFinite(erf(0.25));
}

pub fn checkF64ErfThreeQuarterFinite(): bool {
    return std.math.isFinite(erf(0.75));
}

pub fn checkF64ErfSmallPosFinite(): bool {
    return std.math.isFinite(erf(0.125));
}

pub fn checkF64ErfNotQuietNan(): bool {
    return (@as(u64, @bitCast(erf(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `erfc`
pub fn oracleF64Erfc(): F64KernelOracle {
    return F64KernelOracle { name: "erfc", x0: 0.0, y0: 1.0, x1: 1.0, y1: 0.15729920705028513, tol: 1.0e-5 };
}

pub fn verifyF64Erfc(): bool {
    let o = oracleF64Erfc();
    let r0 = erfc(o.x0);
    let r1 = erfc(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64ErfcHalfInputFinite(): bool {
    return std.math.isFinite(erfc(0.5));
}

pub fn checkF64ErfcUnitInputFinite(): bool {
    return std.math.isFinite(erfc(1.0));
}

pub fn checkF64ErfcQuarterInputFinite(): bool {
    return std.math.isFinite(erfc(0.25));
}

pub fn checkF64ErfcThreeQuarterFinite(): bool {
    return std.math.isFinite(erfc(0.75));
}

pub fn checkF64ErfcSmallPosFinite(): bool {
    return std.math.isFinite(erfc(0.125));
}

pub fn checkF64ErfcNotQuietNan(): bool {
    return (@as(u64, @bitCast(erfc(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `j0`
pub fn oracleF64J0(): F64KernelOracle {
    return F64KernelOracle { name: "j0", x0: 0.0, y0: 1.0, x1: 1.0, y1: 0.7651976865579666, tol: 1.0e-5 };
}

pub fn verifyF64J0(): bool {
    let o = oracleF64J0();
    let r0 = j0(o.x0);
    let r1 = j0(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64J0HalfInputFinite(): bool {
    return std.math.isFinite(j0(0.5));
}

pub fn checkF64J0UnitInputFinite(): bool {
    return std.math.isFinite(j0(1.0));
}

pub fn checkF64J0QuarterInputFinite(): bool {
    return std.math.isFinite(j0(0.25));
}

pub fn checkF64J0ThreeQuarterFinite(): bool {
    return std.math.isFinite(j0(0.75));
}

pub fn checkF64J0SmallPosFinite(): bool {
    return std.math.isFinite(j0(0.125));
}

pub fn checkF64J0NotQuietNan(): bool {
    return (@as(u64, @bitCast(j0(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `j1`
pub fn oracleF64J1(): F64KernelOracle {
    return F64KernelOracle { name: "j1", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.44005058574493355, tol: 1.0e-5 };
}

pub fn verifyF64J1(): bool {
    let o = oracleF64J1();
    let r0 = j1(o.x0);
    let r1 = j1(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64J1HalfInputFinite(): bool {
    return std.math.isFinite(j1(0.5));
}

pub fn checkF64J1UnitInputFinite(): bool {
    return std.math.isFinite(j1(1.0));
}

pub fn checkF64J1QuarterInputFinite(): bool {
    return std.math.isFinite(j1(0.25));
}

pub fn checkF64J1ThreeQuarterFinite(): bool {
    return std.math.isFinite(j1(0.75));
}

pub fn checkF64J1SmallPosFinite(): bool {
    return std.math.isFinite(j1(0.125));
}

pub fn checkF64J1NotQuietNan(): bool {
    return (@as(u64, @bitCast(j1(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `tgamma`
pub fn oracleF64Tgamma(): F64KernelOracle {
    return F64KernelOracle { name: "tgamma", x0: 1.0, y0: 1.0, x1: 5.0, y1: 24.0, tol: 1.0e-5 };
}

pub fn verifyF64Tgamma(): bool {
    let o = oracleF64Tgamma();
    let r0 = tgamma(o.x0);
    let r1 = tgamma(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64TgammaHalfInputFinite(): bool {
    return std.math.isFinite(tgamma(0.5));
}

pub fn checkF64TgammaUnitInputFinite(): bool {
    return std.math.isFinite(tgamma(1.0));
}

pub fn checkF64TgammaQuarterInputFinite(): bool {
    return std.math.isFinite(tgamma(0.25));
}

pub fn checkF64TgammaThreeQuarterFinite(): bool {
    return std.math.isFinite(tgamma(0.75));
}

pub fn checkF64TgammaSmallPosFinite(): bool {
    return std.math.isFinite(tgamma(0.125));
}

pub fn checkF64TgammaNotQuietNan(): bool {
    return (@as(u64, @bitCast(tgamma(0.5))) != 0x7FF8000000000000);
}

// Double-precision kernel oracle & bit-level validator for `lgamma`
pub fn oracleF64Lgamma(): F64KernelOracle {
    return F64KernelOracle { name: "lgamma", x0: 1.0, y0: 0.0, x1: 5.0, y1: 3.1780538303479458, tol: 1.0e-5 };
}

pub fn verifyF64Lgamma(): bool {
    let o = oracleF64Lgamma();
    let r0 = lgamma(o.x0);
    let r1 = lgamma(o.x1);
    return checkF64Near(r0, o.y0, o.tol) && checkF64Near(r1, o.y1, o.tol);
}

pub fn checkF64LgammaHalfInputFinite(): bool {
    return std.math.isFinite(lgamma(0.5));
}

pub fn checkF64LgammaUnitInputFinite(): bool {
    return std.math.isFinite(lgamma(1.0));
}

pub fn checkF64LgammaQuarterInputFinite(): bool {
    return std.math.isFinite(lgamma(0.25));
}

pub fn checkF64LgammaThreeQuarterFinite(): bool {
    return std.math.isFinite(lgamma(0.75));
}

pub fn checkF64LgammaSmallPosFinite(): bool {
    return std.math.isFinite(lgamma(0.125));
}

pub fn checkF64LgammaNotQuietNan(): bool {
    return (@as(u64, @bitCast(lgamma(0.5))) != 0x7FF8000000000000);
}

pub fn verifyAllF64Kernels(): bool {
    if (!verifyF64Sin()) { return false; }
    if (!verifyF64Cos()) { return false; }
    if (!verifyF64Tan()) { return false; }
    if (!verifyF64Asin()) { return false; }
    if (!verifyF64Acos()) { return false; }
    if (!verifyF64Atan()) { return false; }
    if (!verifyF64Sinh()) { return false; }
    if (!verifyF64Cosh()) { return false; }
    if (!verifyF64Tanh()) { return false; }
    if (!verifyF64Exp()) { return false; }
    if (!verifyF64Exp2()) { return false; }
    if (!verifyF64Expm1()) { return false; }
    if (!verifyF64Log()) { return false; }
    if (!verifyF64Log2()) { return false; }
    if (!verifyF64Log10()) { return false; }
    if (!verifyF64Log1p()) { return false; }
    if (!verifyF64Sqrt()) { return false; }
    if (!verifyF64Cbrt()) { return false; }
    if (!verifyF64Fabs()) { return false; }
    if (!verifyF64Floor()) { return false; }
    if (!verifyF64Ceil()) { return false; }
    if (!verifyF64Trunc()) { return false; }
    if (!verifyF64Round()) { return false; }
    if (!verifyF64Erf()) { return false; }
    if (!verifyF64Erfc()) { return false; }
    if (!verifyF64J0()) { return false; }
    if (!verifyF64J1()) { return false; }
    if (!verifyF64Tgamma()) { return false; }
    if (!verifyF64Lgamma()) { return false; }
    return true;
}
