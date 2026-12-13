// x86 SSE2/AVX2/AVX-512 variable & immediate shifts, rotations, and horizontal arithmetic.
import { I16x16, I16x32, I16x8, I32x16, I32x4, I32x8, I64x2, I64x4, I64x8, U16x16, U16x32, U16x8, U32x16, U32x4, U32x8, U64x2, U64x4, U64x8 } from "./types.cp";

pub struct X86ShiftArch {
    pub static fn tryNew(): X86ShiftArch { return X86ShiftArch {}; }

    pub fn _mm_slli_epu16(a: U16x8, imm: u4): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epu16(a: U16x8, imm: u4): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epu16(a: U16x8, counts: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epu16(a: U16x8, counts: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_avg_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm_slli_epi16(a: I16x8, imm: u4): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epi16(a: I16x8, imm: u4): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epi16(a: I16x8, counts: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epi16(a: I16x8, counts: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_abs_epi16(a: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_slli_epu32(a: U32x4, imm: u5): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epu32(a: U32x4, imm: u5): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epu32(a: U32x4, counts: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epu32(a: U32x4, counts: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_avg_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm_slli_epi32(a: I32x4, imm: u5): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epi32(a: I32x4, imm: u5): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epi32(a: I32x4, counts: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epi32(a: I32x4, counts: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_abs_epi32(a: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm_slli_epu64(a: U64x2, imm: u6): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epu64(a: U64x2, imm: u6): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epu64(a: U64x2, counts: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epu64(a: U64x2, counts: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_avg_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm_slli_epi64(a: I64x2, imm: u6): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm_srli_epi64(a: I64x2, imm: u6): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm_sllv_epi64(a: I64x2, counts: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm_srlv_epi64(a: I64x2, counts: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm_hadd_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_hsub_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm_abs_epi64(a: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_slli_epu16(a: U16x16, imm: u4): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epu16(a: U16x16, imm: u4): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epu16(a: U16x16, counts: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epu16(a: U16x16, counts: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_avg_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm256_slli_epi16(a: I16x16, imm: u4): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epi16(a: I16x16, imm: u4): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epi16(a: I16x16, counts: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epi16(a: I16x16, counts: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_abs_epi16(a: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_slli_epu32(a: U32x8, imm: u5): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epu32(a: U32x8, imm: u5): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epu32(a: U32x8, counts: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epu32(a: U32x8, counts: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_avg_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm256_slli_epi32(a: I32x8, imm: u5): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epi32(a: I32x8, imm: u5): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epi32(a: I32x8, counts: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epi32(a: I32x8, counts: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_abs_epi32(a: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm256_slli_epu64(a: U64x4, imm: u6): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epu64(a: U64x4, imm: u6): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epu64(a: U64x4, counts: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epu64(a: U64x4, counts: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_avg_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm256_slli_epi64(a: I64x4, imm: u6): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm256_srli_epi64(a: I64x4, imm: u6): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm256_sllv_epi64(a: I64x4, counts: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm256_srlv_epi64(a: I64x4, counts: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm256_hadd_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_hsub_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm256_abs_epi64(a: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_slli_epu16(a: U16x32, imm: u4): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epu16(a: U16x32, imm: u4): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epu16(a: U16x32, counts: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epu16(a: U16x32, counts: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_avg_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm512_slli_epi16(a: I16x32, imm: u4): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epi16(a: I16x32, imm: u4): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epi16(a: I16x32, counts: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epi16(a: I16x32, counts: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let c: u4 = @as(u4, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_abs_epi16(a: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_slli_epu32(a: U32x16, imm: u5): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epu32(a: U32x16, imm: u5): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epu32(a: U32x16, counts: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epu32(a: U32x16, counts: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_avg_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm512_slli_epi32(a: I32x16, imm: u5): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epi32(a: I32x16, imm: u5): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epi32(a: I32x16, counts: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epi32(a: I32x16, counts: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let c: u5 = @as(u5, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_abs_epi32(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn _mm512_slli_epu64(a: U64x8, imm: u6): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epu64(a: U64x8, imm: u6): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epu64(a: U64x8, counts: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epu64(a: U64x8, counts: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_avg_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = (a.v[i] & b.v[i]) +% ((a.v[i] ^ b.v[i]) >> 1) +% ((a.v[i] ^ b.v[i]) & 1);
        }
        return r;
    }
    pub fn _mm512_slli_epi64(a: I64x8, imm: u6): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << imm; }
        return r;
    }
    pub fn _mm512_srli_epi64(a: I64x8, imm: u6): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> imm; }
        return r;
    }
    pub fn _mm512_sllv_epi64(a: I64x8, counts: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] << c;
        }
        return r;
    }
    pub fn _mm512_srlv_epi64(a: I64x8, counts: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let c: u6 = @as(u6, @truncate(@as(u64, @intCast(if (counts.v[i] < 0) { 0 } else { counts.v[i] }))));
            r.v[i] = a.v[i] >> c;
        }
        return r;
    }
    pub fn _mm512_hadd_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_hsub_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] -% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] -% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn _mm512_abs_epi64(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
}
