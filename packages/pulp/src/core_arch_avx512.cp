// x86 AVX-512F/BW/DQ/CD/VL core_arch intrinsic wrappers.
import { F32x16, F64x8, I16x32, I32x16, I64x8, I8x64, M32, M64, U16x32, U32x16, U64x8, U8x64 } from "./types.cp";

pub struct Avx512Arch {
    pub static fn tryNew(): Avx512Arch { return Avx512Arch {}; }

    pub fn _mm512_setzero_ps(): F32x16 { return F32x16.zero(); }
    pub fn _mm512_set1_ps(a: f32): F32x16 { return F32x16.splat(a); }
    pub fn _mm512_add_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm512_mul_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm512_div_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm512_min_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_sqrt_ps(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm512_floor_ps(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm512_ceil_ps(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm512_hadd_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_fmadd_ps(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm512_fmsub_ps(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm512_fnmadd_ps(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm512_fnmsub_ps(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm512_mask_add_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] + b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] + b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] - b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] - b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mul_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] * b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mul_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] * b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_div_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] / b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_div_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] / b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_setzero_pd(): F64x8 { return F64x8.zero(); }
    pub fn _mm512_set1_pd(a: f64): F64x8 { return F64x8.splat(a); }
    pub fn _mm512_add_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] + b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] - b.v[i]; }
        return r;
    }
    pub fn _mm512_mul_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] * b.v[i]; }
        return r;
    }
    pub fn _mm512_div_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] / b.v[i]; }
        return r;
    }
    pub fn _mm512_min_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_sqrt_pd(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @sqrt(a.v[i]); }
        return r;
    }
    pub fn _mm512_floor_pd(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @floor(a.v[i]); }
        return r;
    }
    pub fn _mm512_ceil_pd(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @ceil(a.v[i]); }
        return r;
    }
    pub fn _mm512_hadd_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_fmadd_pd(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm512_fmsub_pd(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm512_fnmadd_pd(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]); }
        return r;
    }
    pub fn _mm512_fnmsub_pd(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]); }
        return r;
    }
    pub fn _mm512_mask_add_pd(src: F64x8, k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] + b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_pd(k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] + b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_pd(src: F64x8, k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] - b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_pd(k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] - b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mul_pd(src: F64x8, k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] * b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mul_pd(k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] * b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_div_pd(src: F64x8, k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] / b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_div_pd(k: u16, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] / b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_set1_epi8(a: i8): I8x64 { return I8x64.splat(a); }
    pub fn _mm512_add_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epu8(a: u8): U8x64 { return U8x64.splat(a); }
    pub fn _mm512_add_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epi16(a: i16): I16x32 { return I16x32.splat(a); }
    pub fn _mm512_add_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epu16(a: u16): U16x32 { return U16x32.splat(a); }
    pub fn _mm512_add_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epi32(a: i32): I32x16 { return I32x16.splat(a); }
    pub fn _mm512_add_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epu32(a: u32): U32x16 { return U32x16.splat(a); }
    pub fn _mm512_add_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epi64(a: i64): I64x8 { return I64x8.splat(a); }
    pub fn _mm512_add_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_set1_epu64(a: u64): U64x8 { return U64x8.splat(a); }
    pub fn _mm512_add_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn _mm512_sub_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn _mm512_mullo_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn _mm512_and_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn _mm512_or_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn _mm512_xor_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn _mm512_min_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn _mm512_max_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
}
