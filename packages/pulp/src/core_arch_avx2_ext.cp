// x86 SSE4.1/AVX/AVX2 unpack, broadcast, gather, scatter, and lane-insert/extract intrinsics.
// Port of crates.io/pulp/src/core_arch/x86/{sse41,avx,avx2}.rs.

import { F32x16, F32x4, F32x8, F64x2, F64x4, F64x8, I16x16, I16x32, I16x8, I32x16, I32x4, I32x8, I64x2, I64x4, I64x8, I8x16, I8x32, I8x64, U16x16, U16x32, U16x8, U32x16, U32x4, U32x8, U64x2, U64x4, U64x8, U8x16, U8x32, U8x64 } from "./types.cp";

pub struct Avx2ExtArch {
    pub static fn tryNew(): Avx2ExtArch { return Avx2ExtArch {}; }

    pub fn _mm_unpacklo_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_ps(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_ps(a: F32x4): F32x4 {
        return F32x4.splat(a.v[0]);
    }
    pub fn _mm_gather_ps(base: []const f32, indices: [4]usize): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_ps(base: []f32, indices: [4]usize, vals: F32x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_ps(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_ps(a: F32x4, b: F32x4, imm_mask: u32): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_pd(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_pd(a: F64x2): F64x2 {
        return F64x2.splat(a.v[0]);
    }
    pub fn _mm_gather_pd(base: []const f64, indices: [2]usize): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_pd(base: []f64, indices: [2]usize, vals: F64x2) {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_pd(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_pd(a: F64x2, b: F64x2, imm_mask: u32): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epi8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epi8(a: I8x16): I8x16 {
        return I8x16.splat(a.v[0]);
    }
    pub fn _mm_gather_epi8(base: []const i8, indices: [16]usize): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epi8(base: []i8, indices: [16]usize, vals: I8x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epi8(a: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epi8(a: I8x16, b: I8x16, imm_mask: u32): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epu8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epu8(a: U8x16): U8x16 {
        return U8x16.splat(a.v[0]);
    }
    pub fn _mm_gather_epu8(base: []const u8, indices: [16]usize): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epu8(base: []u8, indices: [16]usize, vals: U8x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epu8(a: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epu8(a: U8x16, b: U8x16, imm_mask: u32): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epi16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epi16(a: I16x8): I16x8 {
        return I16x8.splat(a.v[0]);
    }
    pub fn _mm_gather_epi16(base: []const i16, indices: [8]usize): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epi16(base: []i16, indices: [8]usize, vals: I16x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epi16(a: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epi16(a: I16x8, b: I16x8, imm_mask: u32): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epu16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epu16(a: U16x8): U16x8 {
        return U16x8.splat(a.v[0]);
    }
    pub fn _mm_gather_epu16(base: []const u16, indices: [8]usize): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epu16(base: []u16, indices: [8]usize, vals: U16x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epu16(a: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epu16(a: U16x8, b: U16x8, imm_mask: u32): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epi32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epi32(a: I32x4): I32x4 {
        return I32x4.splat(a.v[0]);
    }
    pub fn _mm_gather_epi32(base: []const i32, indices: [4]usize): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epi32(base: []i32, indices: [4]usize, vals: I32x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epi32(a: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epi32(a: I32x4, b: I32x4, imm_mask: u32): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epu32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epu32(a: U32x4): U32x4 {
        return U32x4.splat(a.v[0]);
    }
    pub fn _mm_gather_epu32(base: []const u32, indices: [4]usize): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epu32(base: []u32, indices: [4]usize, vals: U32x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epu32(a: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epu32(a: U32x4, b: U32x4, imm_mask: u32): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epi64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epi64(a: I64x2): I64x2 {
        return I64x2.splat(a.v[0]);
    }
    pub fn _mm_gather_epi64(base: []const i64, indices: [2]usize): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epi64(base: []i64, indices: [2]usize, vals: I64x2) {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epi64(a: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epi64(a: I64x2, b: I64x2, imm_mask: u32): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm_unpacklo_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm_unpackhi_epu64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm_broadcast_epu64(a: U64x2): U64x2 {
        return U64x2.splat(a.v[0]);
    }
    pub fn _mm_gather_epu64(base: []const u64, indices: [2]usize): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm_scatter_epu64(base: []u64, indices: [2]usize, vals: U64x2) {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm_reverse_epu64(a: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn _mm_blend_imm_epu64(a: U64x2, b: U64x2, imm_mask: u32): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_ps(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_ps(a: F32x8): F32x8 {
        return F32x8.splat(a.v[0]);
    }
    pub fn _mm256_gather_ps(base: []const f32, indices: [8]usize): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_ps(base: []f32, indices: [8]usize, vals: F32x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_ps(a: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_ps(a: F32x8, b: F32x8, imm_mask: u32): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_pd(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_pd(a: F64x4): F64x4 {
        return F64x4.splat(a.v[0]);
    }
    pub fn _mm256_gather_pd(base: []const f64, indices: [4]usize): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_pd(base: []f64, indices: [4]usize, vals: F64x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_pd(a: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_pd(a: F64x4, b: F64x4, imm_mask: u32): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epi8(a: I8x32, b: I8x32): I8x32 {
        let r = I8x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epi8(a: I8x32): I8x32 {
        return I8x32.splat(a.v[0]);
    }
    pub fn _mm256_gather_epi8(base: []const i8, indices: [32]usize): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epi8(base: []i8, indices: [32]usize, vals: I8x32) {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epi8(a: I8x32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[32 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epi8(a: I8x32, b: I8x32, imm_mask: u32): I8x32 {
        let r = I8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epu8(a: U8x32, b: U8x32): U8x32 {
        let r = U8x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epu8(a: U8x32): U8x32 {
        return U8x32.splat(a.v[0]);
    }
    pub fn _mm256_gather_epu8(base: []const u8, indices: [32]usize): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epu8(base: []u8, indices: [32]usize, vals: U8x32) {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epu8(a: U8x32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[32 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epu8(a: U8x32, b: U8x32, imm_mask: u32): U8x32 {
        let r = U8x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epi16(a: I16x16, b: I16x16): I16x16 {
        let r = I16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epi16(a: I16x16): I16x16 {
        return I16x16.splat(a.v[0]);
    }
    pub fn _mm256_gather_epi16(base: []const i16, indices: [16]usize): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epi16(base: []i16, indices: [16]usize, vals: I16x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epi16(a: I16x16): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epi16(a: I16x16, b: I16x16, imm_mask: u32): I16x16 {
        let r = I16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epu16(a: U16x16, b: U16x16): U16x16 {
        let r = U16x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epu16(a: U16x16): U16x16 {
        return U16x16.splat(a.v[0]);
    }
    pub fn _mm256_gather_epu16(base: []const u16, indices: [16]usize): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epu16(base: []u16, indices: [16]usize, vals: U16x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epu16(a: U16x16): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epu16(a: U16x16, b: U16x16, imm_mask: u32): U16x16 {
        let r = U16x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epi32(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epi32(a: I32x8): I32x8 {
        return I32x8.splat(a.v[0]);
    }
    pub fn _mm256_gather_epi32(base: []const i32, indices: [8]usize): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epi32(base: []i32, indices: [8]usize, vals: I32x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epi32(a: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epi32(a: I32x8, b: I32x8, imm_mask: u32): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epu32(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epu32(a: U32x8): U32x8 {
        return U32x8.splat(a.v[0]);
    }
    pub fn _mm256_gather_epu32(base: []const u32, indices: [8]usize): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epu32(base: []u32, indices: [8]usize, vals: U32x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epu32(a: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epu32(a: U32x8, b: U32x8, imm_mask: u32): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epi64(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epi64(a: I64x4): I64x4 {
        return I64x4.splat(a.v[0]);
    }
    pub fn _mm256_gather_epi64(base: []const i64, indices: [4]usize): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epi64(base: []i64, indices: [4]usize, vals: I64x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epi64(a: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epi64(a: I64x4, b: I64x4, imm_mask: u32): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm256_unpacklo_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm256_unpackhi_epu64(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm256_broadcast_epu64(a: U64x4): U64x4 {
        return U64x4.splat(a.v[0]);
    }
    pub fn _mm256_gather_epu64(base: []const u64, indices: [4]usize): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm256_scatter_epu64(base: []u64, indices: [4]usize, vals: U64x4) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm256_reverse_epu64(a: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn _mm256_blend_imm_epu64(a: U64x4, b: U64x4, imm_mask: u32): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_ps(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_ps(a: F32x16): F32x16 {
        return F32x16.splat(a.v[0]);
    }
    pub fn _mm512_gather_ps(base: []const f32, indices: [16]usize): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_ps(base: []f32, indices: [16]usize, vals: F32x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_ps(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_ps(a: F32x16, b: F32x16, imm_mask: u32): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_pd(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_pd(a: F64x8): F64x8 {
        return F64x8.splat(a.v[0]);
    }
    pub fn _mm512_gather_pd(base: []const f64, indices: [8]usize): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_pd(base: []f64, indices: [8]usize, vals: F64x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_pd(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_pd(a: F64x8, b: F64x8, imm_mask: u32): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let half: usize = 64 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epi8(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let half: usize = 64 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epi8(a: I8x64): I8x64 {
        return I8x64.splat(a.v[0]);
    }
    pub fn _mm512_gather_epi8(base: []const i8, indices: [64]usize): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epi8(base: []i8, indices: [64]usize, vals: I8x64) {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epi8(a: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[64 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epi8(a: I8x64, b: I8x64, imm_mask: u32): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let half: usize = 64 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epu8(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let half: usize = 64 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epu8(a: U8x64): U8x64 {
        return U8x64.splat(a.v[0]);
    }
    pub fn _mm512_gather_epu8(base: []const u8, indices: [64]usize): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epu8(base: []u8, indices: [64]usize, vals: U8x64) {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epu8(a: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[64 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epu8(a: U8x64, b: U8x64, imm_mask: u32): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epi16(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epi16(a: I16x32): I16x32 {
        return I16x32.splat(a.v[0]);
    }
    pub fn _mm512_gather_epi16(base: []const i16, indices: [32]usize): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epi16(base: []i16, indices: [32]usize, vals: I16x32) {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epi16(a: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[32 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epi16(a: I16x32, b: I16x32, imm_mask: u32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epu16(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let half: usize = 32 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epu16(a: U16x32): U16x32 {
        return U16x32.splat(a.v[0]);
    }
    pub fn _mm512_gather_epu16(base: []const u16, indices: [32]usize): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epu16(base: []u16, indices: [32]usize, vals: U16x32) {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epu16(a: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[32 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epu16(a: U16x32, b: U16x32, imm_mask: u32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epi32(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epi32(a: I32x16): I32x16 {
        return I32x16.splat(a.v[0]);
    }
    pub fn _mm512_gather_epi32(base: []const i32, indices: [16]usize): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epi32(base: []i32, indices: [16]usize, vals: I32x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epi32(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epi32(a: I32x16, b: I32x16, imm_mask: u32): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epu32(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epu32(a: U32x16): U32x16 {
        return U32x16.splat(a.v[0]);
    }
    pub fn _mm512_gather_epu32(base: []const u32, indices: [16]usize): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epu32(base: []u32, indices: [16]usize, vals: U32x16) {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epu32(a: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epu32(a: U32x16, b: U32x16, imm_mask: u32): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epi64(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epi64(a: I64x8): I64x8 {
        return I64x8.splat(a.v[0]);
    }
    pub fn _mm512_gather_epi64(base: []const i64, indices: [8]usize): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epi64(base: []i64, indices: [8]usize, vals: I64x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epi64(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epi64(a: I64x8, b: I64x8, imm_mask: u32): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
    pub fn _mm512_unpacklo_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn _mm512_unpackhi_epu64(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn _mm512_broadcast_epu64(a: U64x8): U64x8 {
        return U64x8.splat(a.v[0]);
    }
    pub fn _mm512_gather_epu64(base: []const u64, indices: [8]usize): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { r.v[i] = base[idx]; }
        }
        return r;
    }
    pub fn _mm512_scatter_epu64(base: []u64, indices: [8]usize, vals: U64x8) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let idx: usize = indices[i];
            if (idx < base.len) { base[idx] = vals.v[i]; }
        }
    }
    pub fn _mm512_reverse_epu64(a: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn _mm512_blend_imm_epu64(a: U64x8, b: U64x8, imm_mask: u32): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let bit: u32 = (imm_mask >> @as(u5, @truncate(i & 31))) & 1;
            r.v[i] = if (bit != 0) { b.v[i] } else { a.v[i] };
        }
        return r;
    }
}
