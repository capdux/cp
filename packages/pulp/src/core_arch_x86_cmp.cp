// x86 SSE/AVX/AVX-512 comparison, blendv, and movemask intrinsics.
import { F32x16, F32x4, F32x8, F64x2, F64x4, F64x8, I32x16, I32x4, I32x8, I64x2, I64x4, I64x8, M32, M32x16, M32x4, M32x8, M64, M64x2, M64x4, M64x8 } from "./types.cp";

pub struct X86CmpArch {
    pub static fn tryNew(): X86CmpArch { return X86CmpArch {}; }

    pub fn _mm_cmpeq_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm_cmpneq_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm_cmplt_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm_cmple_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm_cmpgt_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm_cmpge_ps(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm_blendv_ps(a: F32x4, b: F32x4, mask: M32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_movemask_ps(mask: M32x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm_testz_ps(a: M32x4, b: M32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm_cmpeq_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm_cmpneq_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm_cmplt_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm_cmple_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm_cmpgt_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm_cmpge_pd(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm_blendv_pd(a: F64x2, b: F64x2, mask: M64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_movemask_pd(mask: M64x2): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm_testz_pd(a: M64x2, b: M64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm_cmpeq_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm_cmpneq_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm_cmplt_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm_cmple_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm_cmpgt_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm_cmpge_epi32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm_blendv_epi32(a: I32x4, b: I32x4, mask: M32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_movemask_epi32(mask: M32x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm_testz_epi32(a: M32x4, b: M32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm_cmpeq_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm_cmpneq_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm_cmplt_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm_cmple_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm_cmpgt_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm_cmpge_epi64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm_blendv_epi64(a: I64x2, b: I64x2, mask: M64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_movemask_epi64(mask: M64x2): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm_testz_epi64(a: M64x2, b: M64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm256_cmpeq_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpneq_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm256_cmplt_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm256_cmple_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpgt_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpge_ps(a: F32x8, b: F32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm256_blendv_ps(a: F32x8, b: F32x8, mask: M32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_movemask_ps(mask: M32x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm256_testz_ps(a: M32x8, b: M32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm256_cmpeq_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpneq_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm256_cmplt_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm256_cmple_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpgt_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpge_pd(a: F64x4, b: F64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm256_blendv_pd(a: F64x4, b: F64x4, mask: M64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_movemask_pd(mask: M64x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm256_testz_pd(a: M64x4, b: M64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm256_cmpeq_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpneq_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm256_cmplt_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm256_cmple_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpgt_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpge_epi32(a: I32x8, b: I32x8): M32x8 {
        let r = M32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm256_blendv_epi32(a: I32x8, b: I32x8, mask: M32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_movemask_epi32(mask: M32x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm256_testz_epi32(a: M32x8, b: M32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm256_cmpeq_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpneq_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm256_cmplt_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm256_cmple_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpgt_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm256_cmpge_epi64(a: I64x4, b: I64x4): M64x4 {
        let r = M64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm256_blendv_epi64(a: I64x4, b: I64x4, mask: M64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_movemask_epi64(mask: M64x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm256_testz_epi64(a: M64x4, b: M64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm512_cmpeq_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpneq_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm512_cmplt_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm512_cmple_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpgt_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpge_ps(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm512_blendv_ps(a: F32x16, b: F32x16, mask: M32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_movemask_ps(mask: M32x16): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm512_testz_ps(a: M32x16, b: M32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm512_cmpeq_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpneq_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm512_cmplt_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm512_cmple_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpgt_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpge_pd(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm512_blendv_pd(a: F64x8, b: F64x8, mask: M64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_movemask_pd(mask: M64x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm512_testz_pd(a: M64x8, b: M64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm512_cmpeq_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpneq_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm512_cmplt_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm512_cmple_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpgt_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpge_epi32(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm512_blendv_epi32(a: I32x16, b: I32x16, mask: M32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_movemask_epi32(mask: M32x16): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm512_testz_epi32(a: M32x16, b: M32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
    pub fn _mm512_cmpeq_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpneq_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn _mm512_cmplt_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn _mm512_cmple_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpgt_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn _mm512_cmpge_epi64(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn _mm512_blendv_epi64(a: I64x8, b: I64x8, mask: M64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { b.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_movemask_epi64(mask: M64x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) {
                bits |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return bits;
    }
    pub fn _mm512_testz_epi64(a: M64x8, b: M64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((a.v[i].raw & b.v[i].raw) != 0) { return false; }
        }
        return true;
    }
}
