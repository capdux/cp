// Portable 1-lane Scalar SIMD backend (fallback for all architectures).
// Port of crates.io/pulp/src/lib.rs (Scalar).

import { M8, M16, M32, M64, C32, C64 } from "./types.cp";

pub struct Scalar {
    pub static fn new(): Scalar { return Scalar {}; }
    pub fn vectorizeWidthBytes(): usize { return 8; }

    pub fn splat_u8s(x: u8): u8 { return x; }
    pub fn wrappingAdd_u8s(a: u8, b: u8): u8 { return a +% b; }
    pub fn wrappingSub_u8s(a: u8, b: u8): u8 { return a -% b; }
    pub fn wrappingMul_u8s(a: u8, b: u8): u8 { return a *% b; }
    pub fn and_u8s(a: u8, b: u8): u8 { return a & b; }
    pub fn or_u8s(a: u8, b: u8): u8 { return a | b; }
    pub fn xor_u8s(a: u8, b: u8): u8 { return a ^ b; }
    pub fn not_u8s(a: u8): u8 { return ~a; }
    pub fn min_u8s(a: u8, b: u8): u8 { return if (a < b) { a } else { b }; }
    pub fn max_u8s(a: u8, b: u8): u8 { return if (a > b) { a } else { b }; }
    pub fn equal_u8s(a: u8, b: u8): M8 { return M8.new(a == b); }
    pub fn lessThan_u8s(a: u8, b: u8): M8 { return M8.new(a < b); }
    pub fn lessThanOrEqual_u8s(a: u8, b: u8): M8 { return M8.new(a <= b); }
    pub fn greaterThan_u8s(a: u8, b: u8): M8 { return M8.new(a > b); }
    pub fn greaterThanOrEqual_u8s(a: u8, b: u8): M8 { return M8.new(a >= b); }
    pub fn select_u8s(mask: M8, if_true: u8, if_false: u8): u8 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_u8s(a: u8, amount: u3): u8 { return a << amount; }
    pub fn shr_u8s(a: u8, amount: u3): u8 { return a >> amount; }
    pub fn reduceSum_u8s(a: u8): u8 { return a; }
    pub fn splat_i8s(x: i8): i8 { return x; }
    pub fn wrappingAdd_i8s(a: i8, b: i8): i8 { return a +% b; }
    pub fn wrappingSub_i8s(a: i8, b: i8): i8 { return a -% b; }
    pub fn wrappingMul_i8s(a: i8, b: i8): i8 { return a *% b; }
    pub fn and_i8s(a: i8, b: i8): i8 { return a & b; }
    pub fn or_i8s(a: i8, b: i8): i8 { return a | b; }
    pub fn xor_i8s(a: i8, b: i8): i8 { return a ^ b; }
    pub fn not_i8s(a: i8): i8 { return ~a; }
    pub fn min_i8s(a: i8, b: i8): i8 { return if (a < b) { a } else { b }; }
    pub fn max_i8s(a: i8, b: i8): i8 { return if (a > b) { a } else { b }; }
    pub fn equal_i8s(a: i8, b: i8): M8 { return M8.new(a == b); }
    pub fn lessThan_i8s(a: i8, b: i8): M8 { return M8.new(a < b); }
    pub fn lessThanOrEqual_i8s(a: i8, b: i8): M8 { return M8.new(a <= b); }
    pub fn greaterThan_i8s(a: i8, b: i8): M8 { return M8.new(a > b); }
    pub fn greaterThanOrEqual_i8s(a: i8, b: i8): M8 { return M8.new(a >= b); }
    pub fn select_i8s(mask: M8, if_true: i8, if_false: i8): i8 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_i8s(a: i8, amount: u3): i8 { return a << amount; }
    pub fn shr_i8s(a: i8, amount: u3): i8 { return a >> amount; }
    pub fn reduceSum_i8s(a: i8): i8 { return a; }
    pub fn wrappingNeg_i8s(a: i8): i8 { return 0 -% a; }
    pub fn abs_i8s(a: i8): i8 { return if (a < 0) { 0 -% a } else { a }; }
    pub fn splat_u16s(x: u16): u16 { return x; }
    pub fn wrappingAdd_u16s(a: u16, b: u16): u16 { return a +% b; }
    pub fn wrappingSub_u16s(a: u16, b: u16): u16 { return a -% b; }
    pub fn wrappingMul_u16s(a: u16, b: u16): u16 { return a *% b; }
    pub fn and_u16s(a: u16, b: u16): u16 { return a & b; }
    pub fn or_u16s(a: u16, b: u16): u16 { return a | b; }
    pub fn xor_u16s(a: u16, b: u16): u16 { return a ^ b; }
    pub fn not_u16s(a: u16): u16 { return ~a; }
    pub fn min_u16s(a: u16, b: u16): u16 { return if (a < b) { a } else { b }; }
    pub fn max_u16s(a: u16, b: u16): u16 { return if (a > b) { a } else { b }; }
    pub fn equal_u16s(a: u16, b: u16): M16 { return M16.new(a == b); }
    pub fn lessThan_u16s(a: u16, b: u16): M16 { return M16.new(a < b); }
    pub fn lessThanOrEqual_u16s(a: u16, b: u16): M16 { return M16.new(a <= b); }
    pub fn greaterThan_u16s(a: u16, b: u16): M16 { return M16.new(a > b); }
    pub fn greaterThanOrEqual_u16s(a: u16, b: u16): M16 { return M16.new(a >= b); }
    pub fn select_u16s(mask: M16, if_true: u16, if_false: u16): u16 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_u16s(a: u16, amount: u4): u16 { return a << amount; }
    pub fn shr_u16s(a: u16, amount: u4): u16 { return a >> amount; }
    pub fn reduceSum_u16s(a: u16): u16 { return a; }
    pub fn splat_i16s(x: i16): i16 { return x; }
    pub fn wrappingAdd_i16s(a: i16, b: i16): i16 { return a +% b; }
    pub fn wrappingSub_i16s(a: i16, b: i16): i16 { return a -% b; }
    pub fn wrappingMul_i16s(a: i16, b: i16): i16 { return a *% b; }
    pub fn and_i16s(a: i16, b: i16): i16 { return a & b; }
    pub fn or_i16s(a: i16, b: i16): i16 { return a | b; }
    pub fn xor_i16s(a: i16, b: i16): i16 { return a ^ b; }
    pub fn not_i16s(a: i16): i16 { return ~a; }
    pub fn min_i16s(a: i16, b: i16): i16 { return if (a < b) { a } else { b }; }
    pub fn max_i16s(a: i16, b: i16): i16 { return if (a > b) { a } else { b }; }
    pub fn equal_i16s(a: i16, b: i16): M16 { return M16.new(a == b); }
    pub fn lessThan_i16s(a: i16, b: i16): M16 { return M16.new(a < b); }
    pub fn lessThanOrEqual_i16s(a: i16, b: i16): M16 { return M16.new(a <= b); }
    pub fn greaterThan_i16s(a: i16, b: i16): M16 { return M16.new(a > b); }
    pub fn greaterThanOrEqual_i16s(a: i16, b: i16): M16 { return M16.new(a >= b); }
    pub fn select_i16s(mask: M16, if_true: i16, if_false: i16): i16 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_i16s(a: i16, amount: u4): i16 { return a << amount; }
    pub fn shr_i16s(a: i16, amount: u4): i16 { return a >> amount; }
    pub fn reduceSum_i16s(a: i16): i16 { return a; }
    pub fn wrappingNeg_i16s(a: i16): i16 { return 0 -% a; }
    pub fn abs_i16s(a: i16): i16 { return if (a < 0) { 0 -% a } else { a }; }
    pub fn splat_u32s(x: u32): u32 { return x; }
    pub fn wrappingAdd_u32s(a: u32, b: u32): u32 { return a +% b; }
    pub fn wrappingSub_u32s(a: u32, b: u32): u32 { return a -% b; }
    pub fn wrappingMul_u32s(a: u32, b: u32): u32 { return a *% b; }
    pub fn and_u32s(a: u32, b: u32): u32 { return a & b; }
    pub fn or_u32s(a: u32, b: u32): u32 { return a | b; }
    pub fn xor_u32s(a: u32, b: u32): u32 { return a ^ b; }
    pub fn not_u32s(a: u32): u32 { return ~a; }
    pub fn min_u32s(a: u32, b: u32): u32 { return if (a < b) { a } else { b }; }
    pub fn max_u32s(a: u32, b: u32): u32 { return if (a > b) { a } else { b }; }
    pub fn equal_u32s(a: u32, b: u32): M32 { return M32.new(a == b); }
    pub fn lessThan_u32s(a: u32, b: u32): M32 { return M32.new(a < b); }
    pub fn lessThanOrEqual_u32s(a: u32, b: u32): M32 { return M32.new(a <= b); }
    pub fn greaterThan_u32s(a: u32, b: u32): M32 { return M32.new(a > b); }
    pub fn greaterThanOrEqual_u32s(a: u32, b: u32): M32 { return M32.new(a >= b); }
    pub fn select_u32s(mask: M32, if_true: u32, if_false: u32): u32 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_u32s(a: u32, amount: u5): u32 { return a << amount; }
    pub fn shr_u32s(a: u32, amount: u5): u32 { return a >> amount; }
    pub fn reduceSum_u32s(a: u32): u32 { return a; }
    pub fn splat_i32s(x: i32): i32 { return x; }
    pub fn wrappingAdd_i32s(a: i32, b: i32): i32 { return a +% b; }
    pub fn wrappingSub_i32s(a: i32, b: i32): i32 { return a -% b; }
    pub fn wrappingMul_i32s(a: i32, b: i32): i32 { return a *% b; }
    pub fn and_i32s(a: i32, b: i32): i32 { return a & b; }
    pub fn or_i32s(a: i32, b: i32): i32 { return a | b; }
    pub fn xor_i32s(a: i32, b: i32): i32 { return a ^ b; }
    pub fn not_i32s(a: i32): i32 { return ~a; }
    pub fn min_i32s(a: i32, b: i32): i32 { return if (a < b) { a } else { b }; }
    pub fn max_i32s(a: i32, b: i32): i32 { return if (a > b) { a } else { b }; }
    pub fn equal_i32s(a: i32, b: i32): M32 { return M32.new(a == b); }
    pub fn lessThan_i32s(a: i32, b: i32): M32 { return M32.new(a < b); }
    pub fn lessThanOrEqual_i32s(a: i32, b: i32): M32 { return M32.new(a <= b); }
    pub fn greaterThan_i32s(a: i32, b: i32): M32 { return M32.new(a > b); }
    pub fn greaterThanOrEqual_i32s(a: i32, b: i32): M32 { return M32.new(a >= b); }
    pub fn select_i32s(mask: M32, if_true: i32, if_false: i32): i32 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_i32s(a: i32, amount: u5): i32 { return a << amount; }
    pub fn shr_i32s(a: i32, amount: u5): i32 { return a >> amount; }
    pub fn reduceSum_i32s(a: i32): i32 { return a; }
    pub fn wrappingNeg_i32s(a: i32): i32 { return 0 -% a; }
    pub fn abs_i32s(a: i32): i32 { return if (a < 0) { 0 -% a } else { a }; }
    pub fn splat_u64s(x: u64): u64 { return x; }
    pub fn wrappingAdd_u64s(a: u64, b: u64): u64 { return a +% b; }
    pub fn wrappingSub_u64s(a: u64, b: u64): u64 { return a -% b; }
    pub fn wrappingMul_u64s(a: u64, b: u64): u64 { return a *% b; }
    pub fn and_u64s(a: u64, b: u64): u64 { return a & b; }
    pub fn or_u64s(a: u64, b: u64): u64 { return a | b; }
    pub fn xor_u64s(a: u64, b: u64): u64 { return a ^ b; }
    pub fn not_u64s(a: u64): u64 { return ~a; }
    pub fn min_u64s(a: u64, b: u64): u64 { return if (a < b) { a } else { b }; }
    pub fn max_u64s(a: u64, b: u64): u64 { return if (a > b) { a } else { b }; }
    pub fn equal_u64s(a: u64, b: u64): M64 { return M64.new(a == b); }
    pub fn lessThan_u64s(a: u64, b: u64): M64 { return M64.new(a < b); }
    pub fn lessThanOrEqual_u64s(a: u64, b: u64): M64 { return M64.new(a <= b); }
    pub fn greaterThan_u64s(a: u64, b: u64): M64 { return M64.new(a > b); }
    pub fn greaterThanOrEqual_u64s(a: u64, b: u64): M64 { return M64.new(a >= b); }
    pub fn select_u64s(mask: M64, if_true: u64, if_false: u64): u64 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_u64s(a: u64, amount: u6): u64 { return a << amount; }
    pub fn shr_u64s(a: u64, amount: u6): u64 { return a >> amount; }
    pub fn reduceSum_u64s(a: u64): u64 { return a; }
    pub fn splat_i64s(x: i64): i64 { return x; }
    pub fn wrappingAdd_i64s(a: i64, b: i64): i64 { return a +% b; }
    pub fn wrappingSub_i64s(a: i64, b: i64): i64 { return a -% b; }
    pub fn wrappingMul_i64s(a: i64, b: i64): i64 { return a *% b; }
    pub fn and_i64s(a: i64, b: i64): i64 { return a & b; }
    pub fn or_i64s(a: i64, b: i64): i64 { return a | b; }
    pub fn xor_i64s(a: i64, b: i64): i64 { return a ^ b; }
    pub fn not_i64s(a: i64): i64 { return ~a; }
    pub fn min_i64s(a: i64, b: i64): i64 { return if (a < b) { a } else { b }; }
    pub fn max_i64s(a: i64, b: i64): i64 { return if (a > b) { a } else { b }; }
    pub fn equal_i64s(a: i64, b: i64): M64 { return M64.new(a == b); }
    pub fn lessThan_i64s(a: i64, b: i64): M64 { return M64.new(a < b); }
    pub fn lessThanOrEqual_i64s(a: i64, b: i64): M64 { return M64.new(a <= b); }
    pub fn greaterThan_i64s(a: i64, b: i64): M64 { return M64.new(a > b); }
    pub fn greaterThanOrEqual_i64s(a: i64, b: i64): M64 { return M64.new(a >= b); }
    pub fn select_i64s(mask: M64, if_true: i64, if_false: i64): i64 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn shl_i64s(a: i64, amount: u6): i64 { return a << amount; }
    pub fn shr_i64s(a: i64, amount: u6): i64 { return a >> amount; }
    pub fn reduceSum_i64s(a: i64): i64 { return a; }
    pub fn wrappingNeg_i64s(a: i64): i64 { return 0 -% a; }
    pub fn abs_i64s(a: i64): i64 { return if (a < 0) { 0 -% a } else { a }; }
    pub fn splat_f32s(x: f32): f32 { return x; }
    pub fn add_f32s(a: f32, b: f32): f32 { return a + b; }
    pub fn sub_f32s(a: f32, b: f32): f32 { return a - b; }
    pub fn mul_f32s(a: f32, b: f32): f32 { return a * b; }
    pub fn div_f32s(a: f32, b: f32): f32 { return a / b; }
    pub fn neg_f32s(a: f32): f32 { return -a; }
    pub fn abs_f32s(a: f32): f32 { return @abs(a); }
    pub fn sqrt_f32s(a: f32): f32 { return @sqrt(a); }
    pub fn mulAdd_f32s(a: f32, b: f32, c: f32): f32 { return @mulAdd(f32, a, b, c); }
    pub fn mulSub_f32s(a: f32, b: f32, c: f32): f32 { return @mulAdd(f32, a, b, -c); }
    pub fn min_f32s(a: f32, b: f32): f32 { return if (a < b) { a } else { b }; }
    pub fn max_f32s(a: f32, b: f32): f32 { return if (a > b) { a } else { b }; }
    pub fn equal_f32s(a: f32, b: f32): M32 { return M32.new(a == b); }
    pub fn lessThan_f32s(a: f32, b: f32): M32 { return M32.new(a < b); }
    pub fn select_f32s(mask: M32, if_true: f32, if_false: f32): f32 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn reduceSum_f32s(a: f32): f32 { return a; }
    pub fn splat_f64s(x: f64): f64 { return x; }
    pub fn add_f64s(a: f64, b: f64): f64 { return a + b; }
    pub fn sub_f64s(a: f64, b: f64): f64 { return a - b; }
    pub fn mul_f64s(a: f64, b: f64): f64 { return a * b; }
    pub fn div_f64s(a: f64, b: f64): f64 { return a / b; }
    pub fn neg_f64s(a: f64): f64 { return -a; }
    pub fn abs_f64s(a: f64): f64 { return @abs(a); }
    pub fn sqrt_f64s(a: f64): f64 { return @sqrt(a); }
    pub fn mulAdd_f64s(a: f64, b: f64, c: f64): f64 { return @mulAdd(f64, a, b, c); }
    pub fn mulSub_f64s(a: f64, b: f64, c: f64): f64 { return @mulAdd(f64, a, b, -c); }
    pub fn min_f64s(a: f64, b: f64): f64 { return if (a < b) { a } else { b }; }
    pub fn max_f64s(a: f64, b: f64): f64 { return if (a > b) { a } else { b }; }
    pub fn equal_f64s(a: f64, b: f64): M64 { return M64.new(a == b); }
    pub fn lessThan_f64s(a: f64, b: f64): M64 { return M64.new(a < b); }
    pub fn select_f64s(mask: M64, if_true: f64, if_false: f64): f64 { return if (mask.isValid()) { if_true } else { if_false }; }
    pub fn reduceSum_f64s(a: f64): f64 { return a; }
    pub fn splat_c32s(x: C32): C32 { return x; }
    pub fn add_c32s(a: C32, b: C32): C32 { return a.add(b); }
    pub fn sub_c32s(a: C32, b: C32): C32 { return a.sub(b); }
    pub fn mul_c32s(a: C32, b: C32): C32 { return a.mul(b); }
    pub fn conjMul_c32s(a: C32, b: C32): C32 { return a.conjMul(b); }
    pub fn conj_c32s(a: C32): C32 { return a.conj(); }
    pub fn mulAdd_c32s(a: C32, b: C32, c: C32): C32 { return a.mulAdd(b, c); }
    pub fn conjMulAdd_c32s(a: C32, b: C32, c: C32): C32 { return a.conjMulAdd(b, c); }
    pub fn reduceSum_c32s(a: C32): C32 { return a; }
    pub fn splat_c64s(x: C64): C64 { return x; }
    pub fn add_c64s(a: C64, b: C64): C64 { return a.add(b); }
    pub fn sub_c64s(a: C64, b: C64): C64 { return a.sub(b); }
    pub fn mul_c64s(a: C64, b: C64): C64 { return a.mul(b); }
    pub fn conjMul_c64s(a: C64, b: C64): C64 { return a.conjMul(b); }
    pub fn conj_c64s(a: C64): C64 { return a.conj(); }
    pub fn mulAdd_c64s(a: C64, b: C64, c: C64): C64 { return a.mulAdd(b, c); }
    pub fn conjMulAdd_c64s(a: C64, b: C64, c: C64): C64 { return a.conjMulAdd(b, c); }
    pub fn reduceSum_c64s(a: C64): C64 { return a; }
}
