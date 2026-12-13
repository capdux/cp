// AArch64 NEON advanced intrinsics: pairwise ops, dot-product (SDOT/UDOT), FCMA complex rotations, MLA/MLS.
import { I8x16, U8x16, I16x8, U16x8, I32x4, U32x4, I64x2, U64x2, F32x4, F64x2 } from "./types.cp";

pub struct NeonAdvArch {
    pub static fn tryNew(): NeonAdvArch { return NeonAdvArch {}; }

    pub fn vdotq_s32(acc: I32x4, a: I8x16, b: I8x16): I32x4 {
        let r = I32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let sum: i32 = 0;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                sum = sum +% (@as(i32, a.v[i * 4 + k]) *% @as(i32, b.v[i * 4 + k]));
            }
            r.v[i] = r.v[i] +% sum;
        }
        return r;
    }
    pub fn vdotq_u32(acc: U32x4, a: U8x16, b: U8x16): U32x4 {
        let r = U32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            let sum: u32 = 0;
            let k: usize = 0;
            while (k < 4) : (k += 1) {
                sum = sum +% (@as(u32, a.v[i * 4 + k]) *% @as(u32, b.v[i * 4 + k]));
            }
            r.v[i] = r.v[i] +% sum;
        }
        return r;
    }
    pub fn vcaddq_rot90_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] = a.v[p * 2] - b.v[p * 2 + 1];
            r.v[p * 2 + 1] = a.v[p * 2 + 1] + b.v[p * 2];
        }
        return r;
    }
    pub fn vcaddq_rot270_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] = a.v[p * 2] + b.v[p * 2 + 1];
            r.v[p * 2 + 1] = a.v[p * 2 + 1] - b.v[p * 2];
        }
        return r;
    }
    pub fn vcmlaq_f32(acc: F32x4, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: acc.v };
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] += a.v[p * 2] * b.v[p * 2];
            r.v[p * 2 + 1] += a.v[p * 2] * b.v[p * 2 + 1];
        }
        return r;
    }
    pub fn vcmlaq_rot90_f32(acc: F32x4, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: acc.v };
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] -= a.v[p * 2 + 1] * b.v[p * 2 + 1];
            r.v[p * 2 + 1] += a.v[p * 2 + 1] * b.v[p * 2];
        }
        return r;
    }
    pub fn vcmlaq_rot180_f32(acc: F32x4, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: acc.v };
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] -= a.v[p * 2] * b.v[p * 2];
            r.v[p * 2 + 1] -= a.v[p * 2] * b.v[p * 2 + 1];
        }
        return r;
    }
    pub fn vcmlaq_rot270_f32(acc: F32x4, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4 { v: acc.v };
        let p: usize = 0;
        while (p < 2) : (p += 1) {
            r.v[p * 2] += a.v[p * 2 + 1] * b.v[p * 2 + 1];
            r.v[p * 2 + 1] -= a.v[p * 2 + 1] * b.v[p * 2];
        }
        return r;
    }
    pub fn vpaddq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vpmaxq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = if (a.v[i * 2] > a.v[i * 2 + 1]) { a.v[i * 2] } else { a.v[i * 2 + 1] };
            r.v[half + i] = if (b.v[i * 2] > b.v[i * 2 + 1]) { b.v[i * 2] } else { b.v[i * 2 + 1] };
        }
        return r;
    }
    pub fn vpminq_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = if (a.v[i * 2] < a.v[i * 2 + 1]) { a.v[i * 2] } else { a.v[i * 2 + 1] };
            r.v[half + i] = if (b.v[i * 2] < b.v[i * 2 + 1]) { b.v[i * 2] } else { b.v[i * 2 + 1] };
        }
        return r;
    }
    pub fn vmaxvq_f32(a: F32x4): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_f32(a: F32x4): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vcaddq_rot90_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] = a.v[p * 2] - b.v[p * 2 + 1];
            r.v[p * 2 + 1] = a.v[p * 2 + 1] + b.v[p * 2];
        }
        return r;
    }
    pub fn vcaddq_rot270_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] = a.v[p * 2] + b.v[p * 2 + 1];
            r.v[p * 2 + 1] = a.v[p * 2 + 1] - b.v[p * 2];
        }
        return r;
    }
    pub fn vcmlaq_f64(acc: F64x2, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: acc.v };
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] += a.v[p * 2] * b.v[p * 2];
            r.v[p * 2 + 1] += a.v[p * 2] * b.v[p * 2 + 1];
        }
        return r;
    }
    pub fn vcmlaq_rot90_f64(acc: F64x2, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: acc.v };
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] -= a.v[p * 2 + 1] * b.v[p * 2 + 1];
            r.v[p * 2 + 1] += a.v[p * 2 + 1] * b.v[p * 2];
        }
        return r;
    }
    pub fn vcmlaq_rot180_f64(acc: F64x2, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: acc.v };
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] -= a.v[p * 2] * b.v[p * 2];
            r.v[p * 2 + 1] -= a.v[p * 2] * b.v[p * 2 + 1];
        }
        return r;
    }
    pub fn vcmlaq_rot270_f64(acc: F64x2, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2 { v: acc.v };
        let p: usize = 0;
        while (p < 1) : (p += 1) {
            r.v[p * 2] += a.v[p * 2 + 1] * b.v[p * 2 + 1];
            r.v[p * 2 + 1] -= a.v[p * 2 + 1] * b.v[p * 2];
        }
        return r;
    }
    pub fn vpaddq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] + a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] + b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vpmaxq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = if (a.v[i * 2] > a.v[i * 2 + 1]) { a.v[i * 2] } else { a.v[i * 2 + 1] };
            r.v[half + i] = if (b.v[i * 2] > b.v[i * 2 + 1]) { b.v[i * 2] } else { b.v[i * 2 + 1] };
        }
        return r;
    }
    pub fn vpminq_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = if (a.v[i * 2] < a.v[i * 2 + 1]) { a.v[i * 2] } else { a.v[i * 2 + 1] };
            r.v[half + i] = if (b.v[i * 2] < b.v[i * 2 + 1]) { b.v[i * 2] } else { b.v[i * 2 + 1] };
        }
        return r;
    }
    pub fn vmaxvq_f64(a: F64x2): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_f64(a: F64x2): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vmlaq_s8(acc: I8x16, a: I8x16, b: I8x16): I8x16 {
        let r = I8x16 { v: acc.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_s8(acc: I8x16, a: I8x16, b: I8x16): I8x16 {
        let r = I8x16 { v: acc.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_s8(a: I8x16): i8 {
        let acc: i8 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_s8(a: I8x16): i8 {
        let acc: i8 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vabsq_s8(a: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn vnegq_s8(a: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn vmlaq_u8(acc: U8x16, a: U8x16, b: U8x16): U8x16 {
        let r = U8x16 { v: acc.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_u8(acc: U8x16, a: U8x16, b: U8x16): U8x16 {
        let r = U8x16 { v: acc.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_u8(a: U8x16): u8 {
        let acc: u8 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_u8(a: U8x16): u8 {
        let acc: u8 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vmlaq_s16(acc: I16x8, a: I16x8, b: I16x8): I16x8 {
        let r = I16x8 { v: acc.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_s16(acc: I16x8, a: I16x8, b: I16x8): I16x8 {
        let r = I16x8 { v: acc.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_s16(a: I16x8): i16 {
        let acc: i16 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_s16(a: I16x8): i16 {
        let acc: i16 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vabsq_s16(a: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn vnegq_s16(a: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn vmlaq_u16(acc: U16x8, a: U16x8, b: U16x8): U16x8 {
        let r = U16x8 { v: acc.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_u16(acc: U16x8, a: U16x8, b: U16x8): U16x8 {
        let r = U16x8 { v: acc.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_u16(a: U16x8): u16 {
        let acc: u16 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_u16(a: U16x8): u16 {
        let acc: u16 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vmlaq_s32(acc: I32x4, a: I32x4, b: I32x4): I32x4 {
        let r = I32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_s32(acc: I32x4, a: I32x4, b: I32x4): I32x4 {
        let r = I32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_s32(a: I32x4): i32 {
        let acc: i32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_s32(a: I32x4): i32 {
        let acc: i32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vabsq_s32(a: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn vnegq_s32(a: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn vmlaq_u32(acc: U32x4, a: U32x4, b: U32x4): U32x4 {
        let r = U32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_u32(acc: U32x4, a: U32x4, b: U32x4): U32x4 {
        let r = U32x4 { v: acc.v };
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_u32(a: U32x4): u32 {
        let acc: u32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_u32(a: U32x4): u32 {
        let acc: u32 = a.v[0];
        let i: usize = 1;
        while (i < 4) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vmlaq_s64(acc: I64x2, a: I64x2, b: I64x2): I64x2 {
        let r = I64x2 { v: acc.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_s64(acc: I64x2, a: I64x2, b: I64x2): I64x2 {
        let r = I64x2 { v: acc.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_s64(a: I64x2): i64 {
        let acc: i64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_s64(a: I64x2): i64 {
        let acc: i64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vabsq_s64(a: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    pub fn vnegq_s64(a: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn vmlaq_u64(acc: U64x2, a: U64x2, b: U64x2): U64x2 {
        let r = U64x2 { v: acc.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = r.v[i] +% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vmlsq_u64(acc: U64x2, a: U64x2, b: U64x2): U64x2 {
        let r = U64x2 { v: acc.v };
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = r.v[i] -% (a.v[i] *% b.v[i]); }
        return r;
    }
    pub fn vpaddq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2] +% a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2] +% b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vmaxvq_u64(a: U64x2): u64 {
        let acc: u64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn vminvq_u64(a: U64x2): u64 {
        let acc: u64 = a.v[0];
        let i: usize = 1;
        while (i < 2) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
}
