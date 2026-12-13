// AArch64 NEON extended intrinsics: zip, unzip, transpose, bitselect, comparisons, saturating ops.
import { F32x4, F64x2, I16x8, I32x4, I64x2, I8x16, M16, M16x8, M32, M32x4, M64, M64x2, M8, M8x16, U16x8, U32x4, U64x2, U8x16 } from "./types.cp";

pub struct NeonExtArch {
    pub static fn tryNew(): NeonExtArch { return NeonExtArch {}; }

    pub fn vbslq_f32(mask: M32x4, a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_f32(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_f32(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_f32(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_f32(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_f32(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_f32(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vbslq_f64(mask: M64x2, a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_f64(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_f64(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_f64(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_f64(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_f64(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_f64(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vbslq_s8(mask: M8x16, a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_s8(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_s8(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_s8(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_s8(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_s8(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_s8(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_u8(mask: M8x16, a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_u8(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_u8(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_u8(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_u8(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_u8(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_u8(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_s16(mask: M16x8, a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_s16(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_s16(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_s16(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_s16(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_s16(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_s16(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_u16(mask: M16x8, a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_u16(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_u16(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_u16(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_u16(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_u16(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_u16(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_s32(mask: M32x4, a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_s32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_s32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_s32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_s32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_s32(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_s32(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_u32(mask: M32x4, a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_u32(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_u32(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_u32(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_u32(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_u32(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_u32(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_s64(mask: M64x2, a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_s64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_s64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_s64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_s64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_s64(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_s64(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn vbslq_u64(mask: M64x2, a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn vceqq_u64(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn vcgtq_u64(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn vcgeq_u64(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn vcltq_u64(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn vcleq_u64(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn vzip1q_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn vzip2q_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn vuzp1q_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn vuzp2q_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn vqaddq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn vqsubq_u64(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
}
