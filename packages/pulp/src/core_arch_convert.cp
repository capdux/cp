// Portable SIMD type conversions, widening, narrowing, and bitcast intrinsics.
import { U8x16, I8x16, U16x8, I16x8, U32x4, I32x4, U64x2, I64x2, F32x4, F64x2, U8x32, I8x32, U16x16, I16x16, U32x8, I32x8, U64x4, I64x4, F32x8, F64x4, U8x64, I8x64, U16x32, I16x32, U32x16, I32x16, U64x8, I64x8, F32x16, F64x8 } from "./types.cp";

pub struct SimdConvert {
    pub static fn new(): SimdConvert { return SimdConvert {}; }

    pub fn _mm_cvtepi32_ps(a: I32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm_cvtps_epi32(a: F32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm_cvttps_epi32(a: F32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm_cvtepu32_ps(a: U32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm_cvtepi64_pd(a: I64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm_cvtpd_epi64(a: F64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm_cvttpd_epi64(a: F64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm_cvtepu64_pd(a: U64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm_castps_si(a: F32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm_castsi_ps(a: U32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm_castpd_si(a: F64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm_castsi_pd(a: U64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm_cvtps_pd_lo(a: F32x4): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(f64, a.v[i]); }
        return r;
    }
    pub fn _mm_cvtps_pd_hi(a: F32x4): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(f64, a.v[2 + i]); }
        return r;
    }
    pub fn _mm_cvtpd_ps_pair(lo: F64x2, hi: F64x2): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            r.v[i] = @floatCast(lo.v[i]);
            r.v[2 + i] = @floatCast(hi.v[i]);
        }
        return r;
    }
    pub fn _mm256_cvtepi32_ps(a: I32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm256_cvtps_epi32(a: F32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm256_cvttps_epi32(a: F32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm256_cvtepu32_ps(a: U32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm256_cvtepi64_pd(a: I64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm256_cvtpd_epi64(a: F64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm256_cvttpd_epi64(a: F64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm256_cvtepu64_pd(a: U64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm256_castps_si(a: F32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm256_castsi_ps(a: U32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm256_castpd_si(a: F64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm256_castsi_pd(a: U64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm256_cvtps_pd_lo(a: F32x8): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(f64, a.v[i]); }
        return r;
    }
    pub fn _mm256_cvtps_pd_hi(a: F32x8): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(f64, a.v[4 + i]); }
        return r;
    }
    pub fn _mm256_cvtpd_ps_pair(lo: F64x4, hi: F64x4): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = @floatCast(lo.v[i]);
            r.v[4 + i] = @floatCast(hi.v[i]);
        }
        return r;
    }
    pub fn _mm512_cvtepi32_ps(a: I32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm512_cvtps_epi32(a: F32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm512_cvttps_epi32(a: F32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm512_cvtepu32_ps(a: U32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm512_cvtepi64_pd(a: I64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm512_cvtpd_epi64(a: F64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @intFromFloat(@round(a.v[i])); }
        return r;
    }
    pub fn _mm512_cvttpd_epi64(a: F64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @intFromFloat(@trunc(a.v[i])); }
        return r;
    }
    pub fn _mm512_cvtepu64_pd(a: U64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floatFromInt(a.v[i]); }
        return r;
    }
    pub fn _mm512_castps_si(a: F32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm512_castsi_ps(a: U32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm512_castpd_si(a: F64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm512_castsi_pd(a: U64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @bitCast(a.v[i]); }
        return r;
    }
    pub fn _mm512_cvtps_pd_lo(a: F32x16): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(f64, a.v[i]); }
        return r;
    }
    pub fn _mm512_cvtps_pd_hi(a: F32x16): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(f64, a.v[8 + i]); }
        return r;
    }
    pub fn _mm512_cvtpd_ps_pair(lo: F64x8, hi: F64x8): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @floatCast(lo.v[i]);
            r.v[8 + i] = @floatCast(hi.v[i]);
        }
        return r;
    }
    pub fn widenLo_u8x16_to_u16x8(a: U8x16): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u16, a.v[i]); }
        return r;
    }
    pub fn widenHi_u8x16_to_u16x8(a: U8x16): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u16, a.v[8 + i]); }
        return r;
    }
    pub fn widenLo_i8x16_to_i16x8(a: I8x16): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i16, a.v[i]); }
        return r;
    }
    pub fn widenHi_i8x16_to_i16x8(a: I8x16): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i16, a.v[8 + i]); }
        return r;
    }
    pub fn widenLo_u16x8_to_u32x4(a: U16x8): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(u32, a.v[i]); }
        return r;
    }
    pub fn widenHi_u16x8_to_u32x4(a: U16x8): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(u32, a.v[4 + i]); }
        return r;
    }
    pub fn widenLo_i16x8_to_i32x4(a: I16x8): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(i32, a.v[i]); }
        return r;
    }
    pub fn widenHi_i16x8_to_i32x4(a: I16x8): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(i32, a.v[4 + i]); }
        return r;
    }
    pub fn widenLo_u32x4_to_u64x2(a: U32x4): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(u64, a.v[i]); }
        return r;
    }
    pub fn widenHi_u32x4_to_u64x2(a: U32x4): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(u64, a.v[2 + i]); }
        return r;
    }
    pub fn widenLo_i32x4_to_i64x2(a: I32x4): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(i64, a.v[i]); }
        return r;
    }
    pub fn widenHi_i32x4_to_i64x2(a: I32x4): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @as(i64, a.v[2 + i]); }
        return r;
    }
    pub fn widenLo_u8x32_to_u16x16(a: U8x32): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(u16, a.v[i]); }
        return r;
    }
    pub fn widenHi_u8x32_to_u16x16(a: U8x32): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(u16, a.v[16 + i]); }
        return r;
    }
    pub fn widenLo_i8x32_to_i16x16(a: I8x32): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(i16, a.v[i]); }
        return r;
    }
    pub fn widenHi_i8x32_to_i16x16(a: I8x32): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(i16, a.v[16 + i]); }
        return r;
    }
    pub fn widenLo_u16x16_to_u32x8(a: U16x16): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u32, a.v[i]); }
        return r;
    }
    pub fn widenHi_u16x16_to_u32x8(a: U16x16): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u32, a.v[8 + i]); }
        return r;
    }
    pub fn widenLo_i16x16_to_i32x8(a: I16x16): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i32, a.v[i]); }
        return r;
    }
    pub fn widenHi_i16x16_to_i32x8(a: I16x16): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i32, a.v[8 + i]); }
        return r;
    }
    pub fn widenLo_u32x8_to_u64x4(a: U32x8): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(u64, a.v[i]); }
        return r;
    }
    pub fn widenHi_u32x8_to_u64x4(a: U32x8): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(u64, a.v[4 + i]); }
        return r;
    }
    pub fn widenLo_i32x8_to_i64x4(a: I32x8): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(i64, a.v[i]); }
        return r;
    }
    pub fn widenHi_i32x8_to_i64x4(a: I32x8): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @as(i64, a.v[4 + i]); }
        return r;
    }
    pub fn widenLo_u8x64_to_u16x32(a: U8x64): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = @as(u16, a.v[i]); }
        return r;
    }
    pub fn widenHi_u8x64_to_u16x32(a: U8x64): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = @as(u16, a.v[32 + i]); }
        return r;
    }
    pub fn widenLo_i8x64_to_i16x32(a: I8x64): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = @as(i16, a.v[i]); }
        return r;
    }
    pub fn widenHi_i8x64_to_i16x32(a: I8x64): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = @as(i16, a.v[32 + i]); }
        return r;
    }
    pub fn widenLo_u16x32_to_u32x16(a: U16x32): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(u32, a.v[i]); }
        return r;
    }
    pub fn widenHi_u16x32_to_u32x16(a: U16x32): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(u32, a.v[16 + i]); }
        return r;
    }
    pub fn widenLo_i16x32_to_i32x16(a: I16x32): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(i32, a.v[i]); }
        return r;
    }
    pub fn widenHi_i16x32_to_i32x16(a: I16x32): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @as(i32, a.v[16 + i]); }
        return r;
    }
    pub fn widenLo_u32x16_to_u64x8(a: U32x16): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u64, a.v[i]); }
        return r;
    }
    pub fn widenHi_u32x16_to_u64x8(a: U32x16): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(u64, a.v[8 + i]); }
        return r;
    }
    pub fn widenLo_i32x16_to_i64x8(a: I32x16): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i64, a.v[i]); }
        return r;
    }
    pub fn widenHi_i32x16_to_i64x8(a: I32x16): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @as(i64, a.v[8 + i]); }
        return r;
    }
}
