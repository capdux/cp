// packages/compiler-builtins/src/libm_f32_kernels.cp — IEEE-754 Single-Precision (f32) Kernels & Reference Oracles

const std = @import("std");
import { fabs, sinf, cosf, tanf, asinf, acosf, atanf, sinhf, coshf, tanhf, expf, exp2f, expm1f, logf, log2f, log10f, log1pf, sqrtf, cbrtf, fabsf, floorf, ceilf, truncf, roundf, erff, erfcf } from "./libm_core.cp";

pub struct F32KernelOracle {
    pub name: []const u8;
    pub x0: f32;
    pub y0: f32;
    pub x1: f32;
    pub y1: f32;
    pub tol: f32;
}

pub fn checkF32Near(actual: f32, expected: f32, tol: f32): bool {
    return @abs(actual - expected) <= tol;
}

pub fn f32SignBit(x: f32): bool {
    let b: u32 = @bitCast(x);
    return (b >> 31) != 0;
}

pub fn f32ExponentUnbiased(x: f32): i32 {
    let b: u32 = @bitCast(x);
    return @as(i32, @intCast((b >> 23) & 0xFF)) - 127;
}

pub fn f32Mantissa(x: f32): u32 {
    let b: u32 = @bitCast(x);
    return b & 0x7FFFFF;
}

// Single-precision kernel oracle & bit-level validator for `sinf`
pub fn oracleF32Sinf(): F32KernelOracle {
    return F32KernelOracle { name: "sinf", x0: 0.0, y0: 0.0, x1: 1.5707964, y1: 1.0, tol: 1.0e-4 };
}

pub fn verifyF32Sinf(): bool {
    let o = oracleF32Sinf();
    let r0 = sinf(o.x0);
    let r1 = sinf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32SinfZeroInputFinite(): bool {
    return std.math.isFinite(sinf(0.5));
}

pub fn checkF32SinfUnitInputFinite(): bool {
    return std.math.isFinite(sinf(1.0));
}

pub fn checkF32SinfQuarterInputFinite(): bool {
    return std.math.isFinite(sinf(0.25));
}

pub fn checkF32SinfThreeQuarterFinite(): bool {
    return std.math.isFinite(sinf(0.75));
}

pub fn checkF32SinfSmallPosFinite(): bool {
    return std.math.isFinite(sinf(0.125));
}

pub fn checkF32SinfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(sinf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `cosf`
pub fn oracleF32Cosf(): F32KernelOracle {
    return F32KernelOracle { name: "cosf", x0: 0.0, y0: 1.0, x1: 3.1415927, y1: -1.0, tol: 1.0e-4 };
}

pub fn verifyF32Cosf(): bool {
    let o = oracleF32Cosf();
    let r0 = cosf(o.x0);
    let r1 = cosf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32CosfZeroInputFinite(): bool {
    return std.math.isFinite(cosf(0.5));
}

pub fn checkF32CosfUnitInputFinite(): bool {
    return std.math.isFinite(cosf(1.0));
}

pub fn checkF32CosfQuarterInputFinite(): bool {
    return std.math.isFinite(cosf(0.25));
}

pub fn checkF32CosfThreeQuarterFinite(): bool {
    return std.math.isFinite(cosf(0.75));
}

pub fn checkF32CosfSmallPosFinite(): bool {
    return std.math.isFinite(cosf(0.125));
}

pub fn checkF32CosfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(cosf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `tanf`
pub fn oracleF32Tanf(): F32KernelOracle {
    return F32KernelOracle { name: "tanf", x0: 0.0, y0: 0.0, x1: 0.7853982, y1: 1.0, tol: 1.0e-4 };
}

pub fn verifyF32Tanf(): bool {
    let o = oracleF32Tanf();
    let r0 = tanf(o.x0);
    let r1 = tanf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32TanfZeroInputFinite(): bool {
    return std.math.isFinite(tanf(0.5));
}

pub fn checkF32TanfUnitInputFinite(): bool {
    return std.math.isFinite(tanf(1.0));
}

pub fn checkF32TanfQuarterInputFinite(): bool {
    return std.math.isFinite(tanf(0.25));
}

pub fn checkF32TanfThreeQuarterFinite(): bool {
    return std.math.isFinite(tanf(0.75));
}

pub fn checkF32TanfSmallPosFinite(): bool {
    return std.math.isFinite(tanf(0.125));
}

pub fn checkF32TanfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(tanf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `asinf`
pub fn oracleF32Asinf(): F32KernelOracle {
    return F32KernelOracle { name: "asinf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.5707964, tol: 1.0e-4 };
}

pub fn verifyF32Asinf(): bool {
    let o = oracleF32Asinf();
    let r0 = asinf(o.x0);
    let r1 = asinf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32AsinfZeroInputFinite(): bool {
    return std.math.isFinite(asinf(0.5));
}

pub fn checkF32AsinfUnitInputFinite(): bool {
    return std.math.isFinite(asinf(1.0));
}

pub fn checkF32AsinfQuarterInputFinite(): bool {
    return std.math.isFinite(asinf(0.25));
}

pub fn checkF32AsinfThreeQuarterFinite(): bool {
    return std.math.isFinite(asinf(0.75));
}

pub fn checkF32AsinfSmallPosFinite(): bool {
    return std.math.isFinite(asinf(0.125));
}

pub fn checkF32AsinfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(asinf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `acosf`
pub fn oracleF32Acosf(): F32KernelOracle {
    return F32KernelOracle { name: "acosf", x0: 1.0, y0: 0.0, x1: 0.0, y1: 1.5707964, tol: 1.0e-4 };
}

pub fn verifyF32Acosf(): bool {
    let o = oracleF32Acosf();
    let r0 = acosf(o.x0);
    let r1 = acosf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32AcosfZeroInputFinite(): bool {
    return std.math.isFinite(acosf(0.5));
}

pub fn checkF32AcosfUnitInputFinite(): bool {
    return std.math.isFinite(acosf(1.0));
}

pub fn checkF32AcosfQuarterInputFinite(): bool {
    return std.math.isFinite(acosf(0.25));
}

pub fn checkF32AcosfThreeQuarterFinite(): bool {
    return std.math.isFinite(acosf(0.75));
}

pub fn checkF32AcosfSmallPosFinite(): bool {
    return std.math.isFinite(acosf(0.125));
}

pub fn checkF32AcosfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(acosf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `atanf`
pub fn oracleF32Atanf(): F32KernelOracle {
    return F32KernelOracle { name: "atanf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.7853982, tol: 1.0e-4 };
}

pub fn verifyF32Atanf(): bool {
    let o = oracleF32Atanf();
    let r0 = atanf(o.x0);
    let r1 = atanf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32AtanfZeroInputFinite(): bool {
    return std.math.isFinite(atanf(0.5));
}

pub fn checkF32AtanfUnitInputFinite(): bool {
    return std.math.isFinite(atanf(1.0));
}

pub fn checkF32AtanfQuarterInputFinite(): bool {
    return std.math.isFinite(atanf(0.25));
}

pub fn checkF32AtanfThreeQuarterFinite(): bool {
    return std.math.isFinite(atanf(0.75));
}

pub fn checkF32AtanfSmallPosFinite(): bool {
    return std.math.isFinite(atanf(0.125));
}

pub fn checkF32AtanfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(atanf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `sinhf`
pub fn oracleF32Sinhf(): F32KernelOracle {
    return F32KernelOracle { name: "sinhf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.1752012, tol: 1.0e-4 };
}

pub fn verifyF32Sinhf(): bool {
    let o = oracleF32Sinhf();
    let r0 = sinhf(o.x0);
    let r1 = sinhf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32SinhfZeroInputFinite(): bool {
    return std.math.isFinite(sinhf(0.5));
}

pub fn checkF32SinhfUnitInputFinite(): bool {
    return std.math.isFinite(sinhf(1.0));
}

pub fn checkF32SinhfQuarterInputFinite(): bool {
    return std.math.isFinite(sinhf(0.25));
}

pub fn checkF32SinhfThreeQuarterFinite(): bool {
    return std.math.isFinite(sinhf(0.75));
}

pub fn checkF32SinhfSmallPosFinite(): bool {
    return std.math.isFinite(sinhf(0.125));
}

pub fn checkF32SinhfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(sinhf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `coshf`
pub fn oracleF32Coshf(): F32KernelOracle {
    return F32KernelOracle { name: "coshf", x0: 0.0, y0: 1.0, x1: 1.0, y1: 1.5430806, tol: 1.0e-4 };
}

pub fn verifyF32Coshf(): bool {
    let o = oracleF32Coshf();
    let r0 = coshf(o.x0);
    let r1 = coshf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32CoshfZeroInputFinite(): bool {
    return std.math.isFinite(coshf(0.5));
}

pub fn checkF32CoshfUnitInputFinite(): bool {
    return std.math.isFinite(coshf(1.0));
}

pub fn checkF32CoshfQuarterInputFinite(): bool {
    return std.math.isFinite(coshf(0.25));
}

pub fn checkF32CoshfThreeQuarterFinite(): bool {
    return std.math.isFinite(coshf(0.75));
}

pub fn checkF32CoshfSmallPosFinite(): bool {
    return std.math.isFinite(coshf(0.125));
}

pub fn checkF32CoshfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(coshf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `tanhf`
pub fn oracleF32Tanhf(): F32KernelOracle {
    return F32KernelOracle { name: "tanhf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.7615942, tol: 1.0e-4 };
}

pub fn verifyF32Tanhf(): bool {
    let o = oracleF32Tanhf();
    let r0 = tanhf(o.x0);
    let r1 = tanhf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32TanhfZeroInputFinite(): bool {
    return std.math.isFinite(tanhf(0.5));
}

pub fn checkF32TanhfUnitInputFinite(): bool {
    return std.math.isFinite(tanhf(1.0));
}

pub fn checkF32TanhfQuarterInputFinite(): bool {
    return std.math.isFinite(tanhf(0.25));
}

pub fn checkF32TanhfThreeQuarterFinite(): bool {
    return std.math.isFinite(tanhf(0.75));
}

pub fn checkF32TanhfSmallPosFinite(): bool {
    return std.math.isFinite(tanhf(0.125));
}

pub fn checkF32TanhfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(tanhf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `expf`
pub fn oracleF32Expf(): F32KernelOracle {
    return F32KernelOracle { name: "expf", x0: 0.0, y0: 1.0, x1: 1.0, y1: 2.7182817, tol: 1.0e-4 };
}

pub fn verifyF32Expf(): bool {
    let o = oracleF32Expf();
    let r0 = expf(o.x0);
    let r1 = expf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32ExpfZeroInputFinite(): bool {
    return std.math.isFinite(expf(0.5));
}

pub fn checkF32ExpfUnitInputFinite(): bool {
    return std.math.isFinite(expf(1.0));
}

pub fn checkF32ExpfQuarterInputFinite(): bool {
    return std.math.isFinite(expf(0.25));
}

pub fn checkF32ExpfThreeQuarterFinite(): bool {
    return std.math.isFinite(expf(0.75));
}

pub fn checkF32ExpfSmallPosFinite(): bool {
    return std.math.isFinite(expf(0.125));
}

pub fn checkF32ExpfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(expf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `exp2f`
pub fn oracleF32Exp2f(): F32KernelOracle {
    return F32KernelOracle { name: "exp2f", x0: 0.0, y0: 1.0, x1: 3.0, y1: 8.0, tol: 1.0e-4 };
}

pub fn verifyF32Exp2f(): bool {
    let o = oracleF32Exp2f();
    let r0 = exp2f(o.x0);
    let r1 = exp2f(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32Exp2fZeroInputFinite(): bool {
    return std.math.isFinite(exp2f(0.5));
}

pub fn checkF32Exp2fUnitInputFinite(): bool {
    return std.math.isFinite(exp2f(1.0));
}

pub fn checkF32Exp2fQuarterInputFinite(): bool {
    return std.math.isFinite(exp2f(0.25));
}

pub fn checkF32Exp2fThreeQuarterFinite(): bool {
    return std.math.isFinite(exp2f(0.75));
}

pub fn checkF32Exp2fSmallPosFinite(): bool {
    return std.math.isFinite(exp2f(0.125));
}

pub fn checkF32Exp2fBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(exp2f(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `expm1f`
pub fn oracleF32Expm1f(): F32KernelOracle {
    return F32KernelOracle { name: "expm1f", x0: 0.0, y0: 0.0, x1: 1.0, y1: 1.7182817, tol: 1.0e-4 };
}

pub fn verifyF32Expm1f(): bool {
    let o = oracleF32Expm1f();
    let r0 = expm1f(o.x0);
    let r1 = expm1f(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32Expm1fZeroInputFinite(): bool {
    return std.math.isFinite(expm1f(0.5));
}

pub fn checkF32Expm1fUnitInputFinite(): bool {
    return std.math.isFinite(expm1f(1.0));
}

pub fn checkF32Expm1fQuarterInputFinite(): bool {
    return std.math.isFinite(expm1f(0.25));
}

pub fn checkF32Expm1fThreeQuarterFinite(): bool {
    return std.math.isFinite(expm1f(0.75));
}

pub fn checkF32Expm1fSmallPosFinite(): bool {
    return std.math.isFinite(expm1f(0.125));
}

pub fn checkF32Expm1fBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(expm1f(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `logf`
pub fn oracleF32Logf(): F32KernelOracle {
    return F32KernelOracle { name: "logf", x0: 1.0, y0: 0.0, x1: 2.7182817, y1: 1.0, tol: 1.0e-4 };
}

pub fn verifyF32Logf(): bool {
    let o = oracleF32Logf();
    let r0 = logf(o.x0);
    let r1 = logf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32LogfZeroInputFinite(): bool {
    return std.math.isFinite(logf(0.5));
}

pub fn checkF32LogfUnitInputFinite(): bool {
    return std.math.isFinite(logf(1.0));
}

pub fn checkF32LogfQuarterInputFinite(): bool {
    return std.math.isFinite(logf(0.25));
}

pub fn checkF32LogfThreeQuarterFinite(): bool {
    return std.math.isFinite(logf(0.75));
}

pub fn checkF32LogfSmallPosFinite(): bool {
    return std.math.isFinite(logf(0.125));
}

pub fn checkF32LogfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(logf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `log2f`
pub fn oracleF32Log2f(): F32KernelOracle {
    return F32KernelOracle { name: "log2f", x0: 1.0, y0: 0.0, x1: 8.0, y1: 3.0, tol: 1.0e-4 };
}

pub fn verifyF32Log2f(): bool {
    let o = oracleF32Log2f();
    let r0 = log2f(o.x0);
    let r1 = log2f(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32Log2fZeroInputFinite(): bool {
    return std.math.isFinite(log2f(0.5));
}

pub fn checkF32Log2fUnitInputFinite(): bool {
    return std.math.isFinite(log2f(1.0));
}

pub fn checkF32Log2fQuarterInputFinite(): bool {
    return std.math.isFinite(log2f(0.25));
}

pub fn checkF32Log2fThreeQuarterFinite(): bool {
    return std.math.isFinite(log2f(0.75));
}

pub fn checkF32Log2fSmallPosFinite(): bool {
    return std.math.isFinite(log2f(0.125));
}

pub fn checkF32Log2fBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(log2f(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `log10f`
pub fn oracleF32Log10f(): F32KernelOracle {
    return F32KernelOracle { name: "log10f", x0: 1.0, y0: 0.0, x1: 100.0, y1: 2.0, tol: 1.0e-4 };
}

pub fn verifyF32Log10f(): bool {
    let o = oracleF32Log10f();
    let r0 = log10f(o.x0);
    let r1 = log10f(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32Log10fZeroInputFinite(): bool {
    return std.math.isFinite(log10f(0.5));
}

pub fn checkF32Log10fUnitInputFinite(): bool {
    return std.math.isFinite(log10f(1.0));
}

pub fn checkF32Log10fQuarterInputFinite(): bool {
    return std.math.isFinite(log10f(0.25));
}

pub fn checkF32Log10fThreeQuarterFinite(): bool {
    return std.math.isFinite(log10f(0.75));
}

pub fn checkF32Log10fSmallPosFinite(): bool {
    return std.math.isFinite(log10f(0.125));
}

pub fn checkF32Log10fBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(log10f(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `log1pf`
pub fn oracleF32Log1pf(): F32KernelOracle {
    return F32KernelOracle { name: "log1pf", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.6931472, tol: 1.0e-4 };
}

pub fn verifyF32Log1pf(): bool {
    let o = oracleF32Log1pf();
    let r0 = log1pf(o.x0);
    let r1 = log1pf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32Log1pfZeroInputFinite(): bool {
    return std.math.isFinite(log1pf(0.5));
}

pub fn checkF32Log1pfUnitInputFinite(): bool {
    return std.math.isFinite(log1pf(1.0));
}

pub fn checkF32Log1pfQuarterInputFinite(): bool {
    return std.math.isFinite(log1pf(0.25));
}

pub fn checkF32Log1pfThreeQuarterFinite(): bool {
    return std.math.isFinite(log1pf(0.75));
}

pub fn checkF32Log1pfSmallPosFinite(): bool {
    return std.math.isFinite(log1pf(0.125));
}

pub fn checkF32Log1pfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(log1pf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `sqrtf`
pub fn oracleF32Sqrtf(): F32KernelOracle {
    return F32KernelOracle { name: "sqrtf", x0: 4.0, y0: 2.0, x1: 9.0, y1: 3.0, tol: 1.0e-4 };
}

pub fn verifyF32Sqrtf(): bool {
    let o = oracleF32Sqrtf();
    let r0 = sqrtf(o.x0);
    let r1 = sqrtf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32SqrtfZeroInputFinite(): bool {
    return std.math.isFinite(sqrtf(0.5));
}

pub fn checkF32SqrtfUnitInputFinite(): bool {
    return std.math.isFinite(sqrtf(1.0));
}

pub fn checkF32SqrtfQuarterInputFinite(): bool {
    return std.math.isFinite(sqrtf(0.25));
}

pub fn checkF32SqrtfThreeQuarterFinite(): bool {
    return std.math.isFinite(sqrtf(0.75));
}

pub fn checkF32SqrtfSmallPosFinite(): bool {
    return std.math.isFinite(sqrtf(0.125));
}

pub fn checkF32SqrtfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(sqrtf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `cbrtf`
pub fn oracleF32Cbrtf(): F32KernelOracle {
    return F32KernelOracle { name: "cbrtf", x0: 8.0, y0: 2.0, x1: 27.0, y1: 3.0, tol: 1.0e-4 };
}

pub fn verifyF32Cbrtf(): bool {
    let o = oracleF32Cbrtf();
    let r0 = cbrtf(o.x0);
    let r1 = cbrtf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32CbrtfZeroInputFinite(): bool {
    return std.math.isFinite(cbrtf(0.5));
}

pub fn checkF32CbrtfUnitInputFinite(): bool {
    return std.math.isFinite(cbrtf(1.0));
}

pub fn checkF32CbrtfQuarterInputFinite(): bool {
    return std.math.isFinite(cbrtf(0.25));
}

pub fn checkF32CbrtfThreeQuarterFinite(): bool {
    return std.math.isFinite(cbrtf(0.75));
}

pub fn checkF32CbrtfSmallPosFinite(): bool {
    return std.math.isFinite(cbrtf(0.125));
}

pub fn checkF32CbrtfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(cbrtf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `fabsf`
pub fn oracleF32Fabsf(): F32KernelOracle {
    return F32KernelOracle { name: "fabsf", x0: -3.5, y0: 3.5, x1: 3.5, y1: 3.5, tol: 1.0e-4 };
}

pub fn verifyF32Fabsf(): bool {
    let o = oracleF32Fabsf();
    let r0 = fabsf(o.x0);
    let r1 = fabsf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32FabsfZeroInputFinite(): bool {
    return std.math.isFinite(fabsf(0.5));
}

pub fn checkF32FabsfUnitInputFinite(): bool {
    return std.math.isFinite(fabsf(1.0));
}

pub fn checkF32FabsfQuarterInputFinite(): bool {
    return std.math.isFinite(fabsf(0.25));
}

pub fn checkF32FabsfThreeQuarterFinite(): bool {
    return std.math.isFinite(fabsf(0.75));
}

pub fn checkF32FabsfSmallPosFinite(): bool {
    return std.math.isFinite(fabsf(0.125));
}

pub fn checkF32FabsfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(fabsf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `floorf`
pub fn oracleF32Floorf(): F32KernelOracle {
    return F32KernelOracle { name: "floorf", x0: 2.7, y0: 2.0, x1: -2.3, y1: -3.0, tol: 1.0e-4 };
}

pub fn verifyF32Floorf(): bool {
    let o = oracleF32Floorf();
    let r0 = floorf(o.x0);
    let r1 = floorf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32FloorfZeroInputFinite(): bool {
    return std.math.isFinite(floorf(0.5));
}

pub fn checkF32FloorfUnitInputFinite(): bool {
    return std.math.isFinite(floorf(1.0));
}

pub fn checkF32FloorfQuarterInputFinite(): bool {
    return std.math.isFinite(floorf(0.25));
}

pub fn checkF32FloorfThreeQuarterFinite(): bool {
    return std.math.isFinite(floorf(0.75));
}

pub fn checkF32FloorfSmallPosFinite(): bool {
    return std.math.isFinite(floorf(0.125));
}

pub fn checkF32FloorfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(floorf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `ceilf`
pub fn oracleF32Ceilf(): F32KernelOracle {
    return F32KernelOracle { name: "ceilf", x0: 2.1, y0: 3.0, x1: -2.9, y1: -2.0, tol: 1.0e-4 };
}

pub fn verifyF32Ceilf(): bool {
    let o = oracleF32Ceilf();
    let r0 = ceilf(o.x0);
    let r1 = ceilf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32CeilfZeroInputFinite(): bool {
    return std.math.isFinite(ceilf(0.5));
}

pub fn checkF32CeilfUnitInputFinite(): bool {
    return std.math.isFinite(ceilf(1.0));
}

pub fn checkF32CeilfQuarterInputFinite(): bool {
    return std.math.isFinite(ceilf(0.25));
}

pub fn checkF32CeilfThreeQuarterFinite(): bool {
    return std.math.isFinite(ceilf(0.75));
}

pub fn checkF32CeilfSmallPosFinite(): bool {
    return std.math.isFinite(ceilf(0.125));
}

pub fn checkF32CeilfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(ceilf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `truncf`
pub fn oracleF32Truncf(): F32KernelOracle {
    return F32KernelOracle { name: "truncf", x0: 2.9, y0: 2.0, x1: -2.9, y1: -2.0, tol: 1.0e-4 };
}

pub fn verifyF32Truncf(): bool {
    let o = oracleF32Truncf();
    let r0 = truncf(o.x0);
    let r1 = truncf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32TruncfZeroInputFinite(): bool {
    return std.math.isFinite(truncf(0.5));
}

pub fn checkF32TruncfUnitInputFinite(): bool {
    return std.math.isFinite(truncf(1.0));
}

pub fn checkF32TruncfQuarterInputFinite(): bool {
    return std.math.isFinite(truncf(0.25));
}

pub fn checkF32TruncfThreeQuarterFinite(): bool {
    return std.math.isFinite(truncf(0.75));
}

pub fn checkF32TruncfSmallPosFinite(): bool {
    return std.math.isFinite(truncf(0.125));
}

pub fn checkF32TruncfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(truncf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `roundf`
pub fn oracleF32Roundf(): F32KernelOracle {
    return F32KernelOracle { name: "roundf", x0: 2.5, y0: 3.0, x1: -2.5, y1: -3.0, tol: 1.0e-4 };
}

pub fn verifyF32Roundf(): bool {
    let o = oracleF32Roundf();
    let r0 = roundf(o.x0);
    let r1 = roundf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32RoundfZeroInputFinite(): bool {
    return std.math.isFinite(roundf(0.5));
}

pub fn checkF32RoundfUnitInputFinite(): bool {
    return std.math.isFinite(roundf(1.0));
}

pub fn checkF32RoundfQuarterInputFinite(): bool {
    return std.math.isFinite(roundf(0.25));
}

pub fn checkF32RoundfThreeQuarterFinite(): bool {
    return std.math.isFinite(roundf(0.75));
}

pub fn checkF32RoundfSmallPosFinite(): bool {
    return std.math.isFinite(roundf(0.125));
}

pub fn checkF32RoundfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(roundf(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `erff`
pub fn oracleF32Erff(): F32KernelOracle {
    return F32KernelOracle { name: "erff", x0: 0.0, y0: 0.0, x1: 1.0, y1: 0.8427008, tol: 1.0e-4 };
}

pub fn verifyF32Erff(): bool {
    let o = oracleF32Erff();
    let r0 = erff(o.x0);
    let r1 = erff(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32ErffZeroInputFinite(): bool {
    return std.math.isFinite(erff(0.5));
}

pub fn checkF32ErffUnitInputFinite(): bool {
    return std.math.isFinite(erff(1.0));
}

pub fn checkF32ErffQuarterInputFinite(): bool {
    return std.math.isFinite(erff(0.25));
}

pub fn checkF32ErffThreeQuarterFinite(): bool {
    return std.math.isFinite(erff(0.75));
}

pub fn checkF32ErffSmallPosFinite(): bool {
    return std.math.isFinite(erff(0.125));
}

pub fn checkF32ErffBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(erff(0.5))) != 0x7FC00000);
}

// Single-precision kernel oracle & bit-level validator for `erfcf`
pub fn oracleF32Erfcf(): F32KernelOracle {
    return F32KernelOracle { name: "erfcf", x0: 0.0, y0: 1.0, x1: 1.0, y1: 0.1572992, tol: 1.0e-4 };
}

pub fn verifyF32Erfcf(): bool {
    let o = oracleF32Erfcf();
    let r0 = erfcf(o.x0);
    let r1 = erfcf(o.x1);
    return checkF32Near(r0, o.y0, o.tol) && checkF32Near(r1, o.y1, o.tol);
}

pub fn checkF32ErfcfZeroInputFinite(): bool {
    return std.math.isFinite(erfcf(0.5));
}

pub fn checkF32ErfcfUnitInputFinite(): bool {
    return std.math.isFinite(erfcf(1.0));
}

pub fn checkF32ErfcfQuarterInputFinite(): bool {
    return std.math.isFinite(erfcf(0.25));
}

pub fn checkF32ErfcfThreeQuarterFinite(): bool {
    return std.math.isFinite(erfcf(0.75));
}

pub fn checkF32ErfcfSmallPosFinite(): bool {
    return std.math.isFinite(erfcf(0.125));
}

pub fn checkF32ErfcfBitRoundtripOk(): bool {
    return (@as(u32, @bitCast(erfcf(0.5))) != 0x7FC00000);
}

pub fn verifyAllF32Kernels(): bool {
    if (!verifyF32Sinf()) { return false; }
    if (!verifyF32Cosf()) { return false; }
    if (!verifyF32Tanf()) { return false; }
    if (!verifyF32Asinf()) { return false; }
    if (!verifyF32Acosf()) { return false; }
    if (!verifyF32Atanf()) { return false; }
    if (!verifyF32Sinhf()) { return false; }
    if (!verifyF32Coshf()) { return false; }
    if (!verifyF32Tanhf()) { return false; }
    if (!verifyF32Expf()) { return false; }
    if (!verifyF32Exp2f()) { return false; }
    if (!verifyF32Expm1f()) { return false; }
    if (!verifyF32Logf()) { return false; }
    if (!verifyF32Log2f()) { return false; }
    if (!verifyF32Log10f()) { return false; }
    if (!verifyF32Log1pf()) { return false; }
    if (!verifyF32Sqrtf()) { return false; }
    if (!verifyF32Cbrtf()) { return false; }
    if (!verifyF32Fabsf()) { return false; }
    if (!verifyF32Floorf()) { return false; }
    if (!verifyF32Ceilf()) { return false; }
    if (!verifyF32Truncf()) { return false; }
    if (!verifyF32Roundf()) { return false; }
    if (!verifyF32Erff()) { return false; }
    if (!verifyF32Erfcf()) { return false; }
    return true;
}
