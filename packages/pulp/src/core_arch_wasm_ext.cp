// WASM32 SIMD128 extended intrinsics: comparisons, bitselect, bitmask, all_true, saturating ops.
import { F32x4, F64x2, I16x8, I32x4, I64x2, I8x16, M16, M16x8, M32, M32x4, M64, M64x2, M8, M8x16, U16x8, U32x4, U64x2, U8x16 } from "./types.cp";

pub struct WasmSimd128ExtArch {
    pub static fn tryNew(): WasmSimd128ExtArch { return WasmSimd128ExtArch {}; }

    pub fn f32x4_eq(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn f32x4_ne(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn f32x4_lt(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn f32x4_le(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn f32x4_gt(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn f32x4_ge(a: F32x4, b: F32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn f32x4_bitselect(a: F32x4, b: F32x4, mask: M32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn f32x4_all_true(a: F32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn f32x4_bitmask(mask: M32x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn f64x2_eq(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn f64x2_ne(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn f64x2_lt(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn f64x2_le(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn f64x2_gt(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn f64x2_ge(a: F64x2, b: F64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn f64x2_bitselect(a: F64x2, b: F64x2, mask: M64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn f64x2_all_true(a: F64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn f64x2_bitmask(mask: M64x2): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn i8x16_eq(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn i8x16_ne(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn i8x16_lt(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn i8x16_le(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn i8x16_gt(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn i8x16_ge(a: I8x16, b: I8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn i8x16_bitselect(a: I8x16, b: I8x16, mask: M8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn i8x16_all_true(a: I8x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn i8x16_bitmask(mask: M8x16): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn i8x16_add_sat(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn i8x16_sub_sat(a: I8x16, b: I8x16): I8x16 {
        let r = I8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn u8x16_eq(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn u8x16_ne(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn u8x16_lt(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn u8x16_le(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn u8x16_gt(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn u8x16_ge(a: U8x16, b: U8x16): M8x16 {
        let r = M8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn u8x16_bitselect(a: U8x16, b: U8x16, mask: M8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn u8x16_all_true(a: U8x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn u8x16_bitmask(mask: M8x16): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn u8x16_add_sat(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn u8x16_sub_sat(a: U8x16, b: U8x16): U8x16 {
        let r = U8x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn i16x8_eq(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn i16x8_ne(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn i16x8_lt(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn i16x8_le(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn i16x8_gt(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn i16x8_ge(a: I16x8, b: I16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn i16x8_bitselect(a: I16x8, b: I16x8, mask: M16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn i16x8_all_true(a: I16x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn i16x8_bitmask(mask: M16x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn i16x8_add_sat(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn i16x8_sub_sat(a: I16x8, b: I16x8): I16x8 {
        let r = I16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn u16x8_eq(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn u16x8_ne(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn u16x8_lt(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn u16x8_le(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn u16x8_gt(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn u16x8_ge(a: U16x8, b: U16x8): M16x8 {
        let r = M16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn u16x8_bitselect(a: U16x8, b: U16x8, mask: M16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn u16x8_all_true(a: U16x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn u16x8_bitmask(mask: M16x8): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn u16x8_add_sat(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn u16x8_sub_sat(a: U16x8, b: U16x8): U16x8 {
        let r = U16x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn i32x4_eq(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn i32x4_ne(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn i32x4_lt(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn i32x4_le(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn i32x4_gt(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn i32x4_ge(a: I32x4, b: I32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn i32x4_bitselect(a: I32x4, b: I32x4, mask: M32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn i32x4_all_true(a: I32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn i32x4_bitmask(mask: M32x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn i32x4_add_sat(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn i32x4_sub_sat(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn u32x4_eq(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn u32x4_ne(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn u32x4_lt(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn u32x4_le(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn u32x4_gt(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn u32x4_ge(a: U32x4, b: U32x4): M32x4 {
        let r = M32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn u32x4_bitselect(a: U32x4, b: U32x4, mask: M32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn u32x4_all_true(a: U32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn u32x4_bitmask(mask: M32x4): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn u32x4_add_sat(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn u32x4_sub_sat(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn i64x2_eq(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn i64x2_ne(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn i64x2_lt(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn i64x2_le(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn i64x2_gt(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn i64x2_ge(a: I64x2, b: I64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn i64x2_bitselect(a: I64x2, b: I64x2, mask: M64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn i64x2_all_true(a: I64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn i64x2_bitmask(mask: M64x2): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn i64x2_add_sat(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn i64x2_sub_sat(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn u64x2_eq(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn u64x2_ne(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn u64x2_lt(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn u64x2_le(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn u64x2_gt(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn u64x2_ge(a: U64x2, b: U64x2): M64x2 {
        let r = M64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn u64x2_bitselect(a: U64x2, b: U64x2, mask: M64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn u64x2_all_true(a: U64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) { if (a.v[i] == 0) { return false; } }
        return true;
    }
    pub fn u64x2_bitmask(mask: M64x2): u32 {
        let bits: u32 = 0;
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (mask.v[i].isValid()) { bits |= (@as(u32, 1) << @as(u5, @truncate(i))); }
        }
        return bits;
    }
    pub fn u64x2_add_sat(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn u64x2_sub_sat(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
}
