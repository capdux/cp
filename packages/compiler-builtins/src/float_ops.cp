// packages/compiler-builtins/src/float_ops.cp — IEEE-754 soft-float arithmetic, comparisons, conversions & powi

const std = @import("std");

pub fn f32ToBits(x: f32): u32 { return @bitCast(x); }
pub fn f32FromBits(b: u32): f32 { return @bitCast(b); }
pub fn f64ToBits(x: f64): u64 { return @bitCast(x); }
pub fn f64FromBits(b: u64): f64 { return @bitCast(b); }

pub fn isNanF32(x: f32): bool { return std.math.isNan(x); }
pub fn isNanF64(x: f64): bool { return std.math.isNan(x); }
pub fn isInfF32(x: f32): bool { return std.math.isInf(x); }
pub fn isInfF64(x: f64): bool { return std.math.isInf(x); }
pub fn isFiniteF32(x: f32): bool { return std.math.isFinite(x); }
pub fn isFiniteF64(x: f64): bool { return std.math.isFinite(x); }

// Arithmetic intrinsics
pub fn addsf3(a: f32, b: f32): f32 { return a + b; }
pub fn adddf3(a: f64, b: f64): f64 { return a + b; }
pub fn subsf3(a: f32, b: f32): f32 { return a - b; }
pub fn subdf3(a: f64, b: f64): f64 { return a - b; }
pub fn mulsf3(a: f32, b: f32): f32 { return a * b; }
pub fn muldf3(a: f64, b: f64): f64 { return a * b; }
pub fn divsf3(a: f32, b: f32): f32 { return a / b; }
pub fn divdf3(a: f64, b: f64): f64 { return a / b; }
pub fn negsf2(a: f32): f32 { return f32FromBits(f32ToBits(a) ^ 0x80000000); }
pub fn negdf2(a: f64): f64 { return f64FromBits(f64ToBits(a) ^ 0x8000000000000000); }

// Comparison intrinsics (GCC/LLVM compiler-rt ABI)
pub fn unordsf2(a: f32, b: f32): i32 { return if (isNanF32(a) || isNanF32(b)) 1 else 0; }
pub fn unorddf2(a: f64, b: f64): i32 { return if (isNanF64(a) || isNanF64(b)) 1 else 0; }
pub fn eqsf2(a: f32, b: f32): i32 { if (isNanF32(a) || isNanF32(b)) { return 1; } return if (a == b) 0 else 1; }
pub fn nesf2(a: f32, b: f32): i32 { return eqsf2(a, b); }
pub fn ltsf2(a: f32, b: f32): i32 { if (isNanF32(a) || isNanF32(b)) { return 1; } return if (a < b) -1 else 0; }
pub fn lesf2(a: f32, b: f32): i32 { if (isNanF32(a) || isNanF32(b)) { return 1; } return if (a <= b) 0 else 1; }
pub fn gtsf2(a: f32, b: f32): i32 { if (isNanF32(a) || isNanF32(b)) { return -1; } return if (a > b) 1 else 0; }
pub fn gesf2(a: f32, b: f32): i32 { if (isNanF32(a) || isNanF32(b)) { return -1; } return if (a >= b) 0 else -1; }

pub fn eqdf2(a: f64, b: f64): i32 { if (isNanF64(a) || isNanF64(b)) { return 1; } return if (a == b) 0 else 1; }
pub fn nedf2(a: f64, b: f64): i32 { return eqdf2(a, b); }
pub fn ltdf2(a: f64, b: f64): i32 { if (isNanF64(a) || isNanF64(b)) { return 1; } return if (a < b) -1 else 0; }
pub fn ledf2(a: f64, b: f64): i32 { if (isNanF64(a) || isNanF64(b)) { return 1; } return if (a <= b) 0 else 1; }
pub fn gtdf2(a: f64, b: f64): i32 { if (isNanF64(a) || isNanF64(b)) { return -1; } return if (a > b) 1 else 0; }
pub fn gedf2(a: f64, b: f64): i32 { if (isNanF64(a) || isNanF64(b)) { return -1; } return if (a >= b) 0 else -1; }

// Conversions
pub fn extendsfdf2(a: f32): f64 { return @as(f64, a); }
pub fn truncdfsf2(a: f64): f32 { return @floatCast(a); }
pub fn floatsisf(a: i32): f32 { return @as(f32, @floatFromInt(a)); }
pub fn floatsidf(a: i32): f64 { return @as(f64, @floatFromInt(a)); }
pub fn floatdisf(a: i64): f32 { return @as(f32, @floatFromInt(a)); }
pub fn floatdidf(a: i64): f64 { return @as(f64, @floatFromInt(a)); }
pub fn floatunsisf(a: u32): f32 { return @as(f32, @floatFromInt(a)); }
pub fn floatunsidf(a: u32): f64 { return @as(f64, @floatFromInt(a)); }
pub fn floatundisf(a: u64): f32 { return @as(f32, @floatFromInt(a)); }
pub fn floatundidf(a: u64): f64 { return @as(f64, @floatFromInt(a)); }
pub fn fixsfsi(a: f32): i32 { return @as(i32, @intFromFloat(a)); }
pub fn fixdfsi(a: f64): i32 { return @as(i32, @intFromFloat(a)); }
pub fn fixsfdi(a: f32): i64 { return @as(i64, @intFromFloat(a)); }
pub fn fixdfdi(a: f64): i64 { return @as(i64, @intFromFloat(a)); }
pub fn fixunssfsi(a: f32): u32 { return @as(u32, @intFromFloat(a)); }
pub fn fixunsdfsi(a: f64): u32 { return @as(u32, @intFromFloat(a)); }
pub fn fixunssfdi(a: f32): u64 { return @as(u64, @intFromFloat(a)); }
pub fn fixunsdfdi(a: f64): u64 { return @as(u64, @intFromFloat(a)); }

// Integer power intrinsics (__powisf2, __powidf2)
pub fn powisf2(a: f32, b: i32): f32 {
    let recip = b < 0;
    let n: u32 = if (recip) @as(u32, @bitCast(0 -% b)) else @as(u32, @bitCast(b));
    let r: f32 = 1.0;
    let base: f32 = a;
    while (n > 0) {
        if ((n & 1) != 0) { r *= base; }
        n >>= 1;
        if (n > 0) { base *= base; }
    }
    return if (recip) (1.0 / r) else r;
}

pub fn powidf2(a: f64, b: i32): f64 {
    let recip = b < 0;
    let n: u32 = if (recip) @as(u32, @bitCast(0 -% b)) else @as(u32, @bitCast(b));
    let r: f64 = 1.0;
    let base: f64 = a;
    while (n > 0) {
        if ((n & 1) != 0) { r *= base; }
        n >>= 1;
        if (n > 0) { base *= base; }
    }
    return if (recip) (1.0 / r) else r;
}
