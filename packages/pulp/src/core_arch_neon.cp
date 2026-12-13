// AArch64 NEON core_arch intrinsic wrappers (pure CP portable implementation).
// Port of crates.io/pulp/src/core_arch/aarch64/mod.rs.

import { F32x4, F64x2, I16x8, I32x4, I64x2, I8x16, U16x8, U32x4, U64x2, U8x16 } from "./types.cp";

pub struct NeonArch {
    pub static fn tryNew(): NeonArch { return NeonArch {}; }

    pub fn vdupq_n_f32(a: f32): F32x4 { return F32x4.splat(a); }
    pub fn vaddq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn vsubq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn vmulq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn vdivq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn vfmaq_f32(a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f32, b.v[i], c.v[i], a.v[i]); }
        return r;
    }
    pub fn vfmsq_f32(a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f32, -b.v[i], c.v[i], a.v[i]); }
        return r;
    }
    pub fn vnegq_f32(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = -a.v[i]; }
        return r;
    }
    pub fn vabsq_f32(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @abs(a.v[i]); }
        return r;
    }
    pub fn vsqrtq_f32(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn vaddvq_f32(a: F32x4): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_f64(a: f64): F64x2 { return F64x2.splat(a); }
    pub fn vaddq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn vsubq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn vmulq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn vdivq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn vfmaq_f64(a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @mulAdd(f64, b.v[i], c.v[i], a.v[i]); }
        return r;
    }
    pub fn vfmsq_f64(a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @mulAdd(f64, -b.v[i], c.v[i], a.v[i]); }
        return r;
    }
    pub fn vnegq_f64(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = -a.v[i]; }
        return r;
    }
    pub fn vabsq_f64(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @abs(a.v[i]); }
        return r;
    }
    pub fn vsqrtq_f64(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn vaddvq_f64(a: F64x2): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < 2) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_s8(a: i8): I8x16 { return I8x16.splat(a); }
    pub fn vaddq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_s8(a: I8x16): i8 {
        let acc: i8 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_u8(a: u8): U8x16 { return U8x16.splat(a); }
    pub fn vaddq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_u8(a: U8x16): u8 {
        let acc: u8 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_s16(a: i16): I16x8 { return I16x8.splat(a); }
    pub fn vaddq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_s16(a: I16x8): i16 {
        let acc: i16 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_u16(a: u16): U16x8 { return U16x8.splat(a); }
    pub fn vaddq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_u16(a: U16x8): u16 {
        let acc: u16 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_s32(a: i32): I32x4 { return I32x4.splat(a); }
    pub fn vaddq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_s32(a: I32x4): i32 {
        let acc: i32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_u32(a: u32): U32x4 { return U32x4.splat(a); }
    pub fn vaddq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_u32(a: U32x4): u32 {
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_s64(a: i64): I64x2 { return I64x2.splat(a); }
    pub fn vaddq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_s64(a: I64x2): i64 {
        let acc: i64 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn vdupq_n_u64(a: u64): U64x2 { return U64x2.splat(a); }
    pub fn vaddq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn vsubq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn vmulq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn vandq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn vorrq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn veorq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn vminq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vmaxq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vaddvq_u64(a: U64x2): u64 {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
}
