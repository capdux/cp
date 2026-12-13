// x86 AVX-512F & AVX-512VL masked float/double math, reductions, compress, and expand intrinsics.
import { F32x4, F64x2, F32x8, F64x4, F32x16, F64x8, I32x4, I32x8, I32x16, I64x2, I64x4, I64x8 } from "./types.cp";

pub struct Avx512MathArch {
    pub static fn tryNew(): Avx512MathArch { return Avx512MathArch {}; }

    pub fn _mm_mask_fmadd_ps(a: F32x4, k: u8, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fmadd_ps(k: u8, a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fmsub_ps(a: F32x4, k: u8, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fmsub_ps(k: u8, a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fnmadd_ps(a: F32x4, k: u8, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fnmadd_ps(k: u8, a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fnmsub_ps(a: F32x4, k: u8, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fnmsub_ps(k: u8, a: F32x4, b: F32x4, c: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_min_ps(src: F32x4, k: u8, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_maskz_min_ps(k: u8, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_mask_max_ps(src: F32x4, k: u8, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_maskz_max_ps(k: u8, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_mask_sqrt_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_abs_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_floor_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_ceil_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_round_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_compress_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm_mask_expand_ps(src: F32x4, k: u8, a: F32x4): F32x4 {
        let r = F32x4 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm_reduce_add_ps(a: F32x4): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm_reduce_mul_ps(a: F32x4): f32 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm_reduce_min_ps(a: F32x4): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm_reduce_max_ps(a: F32x4): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm_mask_fmadd_pd(a: F64x2, k: u8, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2 { v: a.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fmadd_pd(k: u8, a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fmsub_pd(a: F64x2, k: u8, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2 { v: a.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fmsub_pd(k: u8, a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fnmadd_pd(a: F64x2, k: u8, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2 { v: a.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fnmadd_pd(k: u8, a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_fnmsub_pd(a: F64x2, k: u8, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2 { v: a.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_maskz_fnmsub_pd(k: u8, a: F64x2, b: F64x2, c: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm_mask_min_pd(src: F64x2, k: u8, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_maskz_min_pd(k: u8, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_mask_max_pd(src: F64x2, k: u8, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_maskz_max_pd(k: u8, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm_mask_sqrt_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_abs_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_floor_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_ceil_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_round_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm_mask_compress_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm_mask_expand_pd(src: F64x2, k: u8, a: F64x2): F64x2 {
        let r = F64x2 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm_reduce_add_pd(a: F64x2): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < 2) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm_reduce_mul_pd(a: F64x2): f64 {
        let acc: f64 = 1.0;
        let i: usize = 0;
        while (i < 2) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm_reduce_min_pd(a: F64x2): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm_reduce_max_pd(a: F64x2): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm256_mask_fmadd_ps(a: F32x8, k: u8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fmadd_ps(k: u8, a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fmsub_ps(a: F32x8, k: u8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fmsub_ps(k: u8, a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fnmadd_ps(a: F32x8, k: u8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fnmadd_ps(k: u8, a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fnmsub_ps(a: F32x8, k: u8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fnmsub_ps(k: u8, a: F32x8, b: F32x8, c: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_min_ps(src: F32x8, k: u8, a: F32x8, b: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_maskz_min_ps(k: u8, a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_mask_max_ps(src: F32x8, k: u8, a: F32x8, b: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_maskz_max_ps(k: u8, a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_mask_sqrt_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_abs_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_floor_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_ceil_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_round_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_compress_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm256_mask_expand_ps(src: F32x8, k: u8, a: F32x8): F32x8 {
        let r = F32x8 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm256_reduce_add_ps(a: F32x8): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm256_reduce_mul_ps(a: F32x8): f32 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm256_reduce_min_ps(a: F32x8): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm256_reduce_max_ps(a: F32x8): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm256_mask_fmadd_pd(a: F64x4, k: u8, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fmadd_pd(k: u8, a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fmsub_pd(a: F64x4, k: u8, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fmsub_pd(k: u8, a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fnmadd_pd(a: F64x4, k: u8, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fnmadd_pd(k: u8, a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_fnmsub_pd(a: F64x4, k: u8, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4 { v: a.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_maskz_fnmsub_pd(k: u8, a: F64x4, b: F64x4, c: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm256_mask_min_pd(src: F64x4, k: u8, a: F64x4, b: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_maskz_min_pd(k: u8, a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_mask_max_pd(src: F64x4, k: u8, a: F64x4, b: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_maskz_max_pd(k: u8, a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm256_mask_sqrt_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_abs_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_floor_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_ceil_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_round_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm256_mask_compress_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm256_mask_expand_pd(src: F64x4, k: u8, a: F64x4): F64x4 {
        let r = F64x4 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm256_reduce_add_pd(a: F64x4): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm256_reduce_mul_pd(a: F64x4): f64 {
        let acc: f64 = 1.0;
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm256_reduce_min_pd(a: F64x4): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm256_reduce_max_pd(a: F64x4): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm512_mask_fmadd_ps(a: F32x16, k: u16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fmadd_ps(k: u16, a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fmsub_ps(a: F32x16, k: u16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fmsub_ps(k: u16, a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fnmadd_ps(a: F32x16, k: u16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fnmadd_ps(k: u16, a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fnmsub_ps(a: F32x16, k: u16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fnmsub_ps(k: u16, a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_min_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_maskz_min_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_mask_max_ps(src: F32x16, k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_maskz_max_ps(k: u16, a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_mask_sqrt_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_abs_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_floor_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_ceil_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_round_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_compress_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm512_mask_expand_ps(src: F32x16, k: u16, a: F32x16): F32x16 {
        let r = F32x16 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm512_reduce_add_ps(a: F32x16): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm512_reduce_mul_ps(a: F32x16): f32 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm512_reduce_min_ps(a: F32x16): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm512_reduce_max_ps(a: F32x16): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm512_mask_fmadd_pd(a: F64x8, k: u8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fmadd_pd(k: u8, a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fmsub_pd(a: F64x8, k: u8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fmsub_pd(k: u8, a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fnmadd_pd(a: F64x8, k: u8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fnmadd_pd(k: u8, a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_fnmsub_pd(a: F64x8, k: u8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_maskz_fnmsub_pd(k: u8, a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
            }
        }
        return r;
    }
    pub fn _mm512_mask_min_pd(src: F64x8, k: u8, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_maskz_min_pd(k: u8, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_mask_max_pd(src: F64x8, k: u8, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_maskz_max_pd(k: u8, a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
            }
        }
        return r;
    }
    pub fn _mm512_mask_sqrt_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @sqrt(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_abs_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @abs(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_floor_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @floor(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_ceil_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @ceil(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_round_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) { r.v[i] = @round(a.v[i]); }
        }
        return r;
    }
    pub fn _mm512_mask_compress_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let dst_idx: usize = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[dst_idx] = a.v[i];
                dst_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm512_mask_expand_pd(src: F64x8, k: u8, a: F64x8): F64x8 {
        let r = F64x8 { v: src.v };
        let src_idx: usize = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[src_idx];
                src_idx += 1;
            }
        }
        return r;
    }
    pub fn _mm512_reduce_add_pd(a: F64x8): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn _mm512_reduce_mul_pd(a: F64x8): f64 {
        let acc: f64 = 1.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn _mm512_reduce_min_pd(a: F64x8): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn _mm512_reduce_max_pd(a: F64x8): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
}
