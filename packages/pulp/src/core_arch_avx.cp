// x86 AVX/AVX2/FMA core_arch intrinsic wrappers.
import { F32x8, F64x4, I16x16, I32x8, I64x4, I8x32, U16x16, U32x8, U64x4, U8x32 } from "./types.cp";

pub struct AvxArch {
    pub static fn tryNew(): AvxArch { return AvxArch {}; }

    pub fn _mm256_setzero_ps(): F32x8 { return F32x8.zero(); }
    pub fn _mm256_set1_ps(a: f32): F32x8 { return F32x8.splat(a); }
    pub fn _mm256_add_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm256_mul_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm256_div_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm256_min_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_sqrt_ps(a: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm256_floor_ps(a: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm256_ceil_ps(a: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm256_hadd_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_fmadd_ps(a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm256_fmsub_ps(a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm256_fnmadd_ps(a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm256_fnmsub_ps(a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm256_setzero_pd(): F64x4 { return F64x4.zero(); }
    pub fn _mm256_set1_pd(a: f64): F64x4 { return F64x4.splat(a); }
    pub fn _mm256_add_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm256_mul_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm256_div_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm256_min_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_sqrt_pd(a: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm256_floor_pd(a: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm256_ceil_pd(a: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm256_hadd_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_fmadd_pd(a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm256_fmsub_pd(a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm256_fnmadd_pd(a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm256_fnmsub_pd(a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm256_set1_epi8(a: i8): I8x32 { return I8x32.splat(a); }
    pub fn _mm256_add_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epu8(a: u8): U8x32 { return U8x32.splat(a); }
    pub fn _mm256_add_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epi16(a: i16): I16x16 { return I16x16.splat(a); }
    pub fn _mm256_add_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epu16(a: u16): U16x16 { return U16x16.splat(a); }
    pub fn _mm256_add_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epi32(a: i32): I32x8 { return I32x8.splat(a); }
    pub fn _mm256_add_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epu32(a: u32): U32x8 { return U32x8.splat(a); }
    pub fn _mm256_add_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epi64(a: i64): I64x4 { return I64x4.splat(a); }
    pub fn _mm256_add_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_set1_epu64(a: u64): U64x4 { return U64x4.splat(a); }
    pub fn _mm256_add_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm256_sub_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm256_mullo_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm256_and_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm256_or_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm256_xor_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm256_min_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm256_max_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
}
