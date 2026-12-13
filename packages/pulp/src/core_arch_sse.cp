// x86 SSE/SSE2/SSE3/SSSE3/SSE4.1/SSE4.2 core_arch intrinsic wrappers.
import { F32x4, F64x2, I16x8, I32x4, I64x2, I8x16, U16x8, U32x4, U64x2, U8x16 } from "./types.cp";

pub struct SseArch {
    pub static fn tryNew(): SseArch { return SseArch {}; }

    pub fn _mm_setzero_ps(): F32x4 { return F32x4.zero(); }
    pub fn _mm_set1_ps(a: f32): F32x4 { return F32x4.splat(a); }
    pub fn _mm_add_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm_sub_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm_mul_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm_div_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm_min_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_sqrt_ps(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm_floor_ps(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm_ceil_ps(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm_hadd_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_setzero_pd(): F64x2 { return F64x2.zero(); }
    pub fn _mm_set1_pd(a: f64): F64x2 { return F64x2.splat(a); }
    pub fn _mm_add_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm_sub_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm_mul_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm_div_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm_min_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_sqrt_pd(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm_floor_pd(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm_ceil_pd(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm_hadd_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_set1_epi8(a: i8): I8x16 { return I8x16.splat(a); }
    pub fn _mm_add_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epu8(a: u8): U8x16 { return U8x16.splat(a); }
    pub fn _mm_add_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epi16(a: i16): I16x8 { return I16x8.splat(a); }
    pub fn _mm_add_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epu16(a: u16): U16x8 { return U16x8.splat(a); }
    pub fn _mm_add_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epi32(a: i32): I32x4 { return I32x4.splat(a); }
    pub fn _mm_add_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epu32(a: u32): U32x4 { return U32x4.splat(a); }
    pub fn _mm_add_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epi64(a: i64): I64x2 { return I64x2.splat(a); }
    pub fn _mm_add_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_set1_epu64(a: u64): U64x2 { return U64x2.splat(a); }
    pub fn _mm_add_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm_sub_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm_mullo_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm_and_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm_or_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm_xor_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm_min_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm_max_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
}
