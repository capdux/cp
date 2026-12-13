// Portable SIMD shuffle, reverse, interleave, deinterleave, zip, and permute primitives.
import { F32x16, F32x4, F32x8, F64x2, F64x4, F64x8, I32x16, I32x4, I32x8, I64x2, I64x4, I64x8, U32x16, U32x4, U32x8, U64x2, U64x4, U64x8 } from "./types.cp";

pub struct SimdShuffle {
    pub static fn new(): SimdShuffle { return SimdShuffle {}; }

    pub fn reverse_f32x4(a: F32x4): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f32x4(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f32x4(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f32x4(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f32x4(a: F32x4, b: F32x4): F32x4 {
        let r = F32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f32x4(a: F32x4, indices: [4]usize): F32x4 {
        let r = F32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_f32x4(a: F32x4, lane: usize): f32 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_f32x4(a: F32x4, lane: usize, val: f32): F32x4 {
        let r = F32x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_f64x2(a: F64x2): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f64x2(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f64x2(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f64x2(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f64x2(a: F64x2, b: F64x2): F64x2 {
        let r = F64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f64x2(a: F64x2, indices: [2]usize): F64x2 {
        let r = F64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            r.v[i] = a.v[indices[i] % 2];
        }
        return r;
    }
    pub fn extractLane_f64x2(a: F64x2, lane: usize): f64 {
        return a.v[lane % 2];
    }
    pub fn replaceLane_f64x2(a: F64x2, lane: usize, val: f64): F64x2 {
        let r = F64x2 { v: a.v };
        r.v[lane % 2] = val;
        return r;
    }
    pub fn reverse_f32x8(a: F32x8): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f32x8(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f32x8(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f32x8(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f32x8(a: F32x8, b: F32x8): F32x8 {
        let r = F32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f32x8(a: F32x8, indices: [8]usize): F32x8 {
        let r = F32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_f32x8(a: F32x8, lane: usize): f32 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_f32x8(a: F32x8, lane: usize, val: f32): F32x8 {
        let r = F32x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
    pub fn reverse_f64x4(a: F64x4): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f64x4(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f64x4(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f64x4(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f64x4(a: F64x4, b: F64x4): F64x4 {
        let r = F64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f64x4(a: F64x4, indices: [4]usize): F64x4 {
        let r = F64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_f64x4(a: F64x4, lane: usize): f64 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_f64x4(a: F64x4, lane: usize, val: f64): F64x4 {
        let r = F64x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_f32x16(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f32x16(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f32x16(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f32x16(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f32x16(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f32x16(a: F32x16, indices: [16]usize): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[indices[i] % 16];
        }
        return r;
    }
    pub fn extractLane_f32x16(a: F32x16, lane: usize): f32 {
        return a.v[lane % 16];
    }
    pub fn replaceLane_f32x16(a: F32x16, lane: usize, val: f32): F32x16 {
        let r = F32x16 { v: a.v };
        r.v[lane % 16] = val;
        return r;
    }
    pub fn reverse_f64x8(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_f64x8(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_f64x8(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_f64x8(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_f64x8(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_f64x8(a: F64x8, indices: [8]usize): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_f64x8(a: F64x8, lane: usize): f64 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_f64x8(a: F64x8, lane: usize, val: f64): F64x8 {
        let r = F64x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
    pub fn reverse_i32x4(a: I32x4): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i32x4(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i32x4(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i32x4(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i32x4(a: I32x4, b: I32x4): I32x4 {
        let r = I32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i32x4(a: I32x4, indices: [4]usize): I32x4 {
        let r = I32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_i32x4(a: I32x4, lane: usize): i32 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_i32x4(a: I32x4, lane: usize, val: i32): I32x4 {
        let r = I32x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_u32x4(a: U32x4): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u32x4(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u32x4(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u32x4(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u32x4(a: U32x4, b: U32x4): U32x4 {
        let r = U32x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u32x4(a: U32x4, indices: [4]usize): U32x4 {
        let r = U32x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_u32x4(a: U32x4, lane: usize): u32 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_u32x4(a: U32x4, lane: usize, val: u32): U32x4 {
        let r = U32x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_i32x8(a: I32x8): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i32x8(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i32x8(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i32x8(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i32x8(a: I32x8, b: I32x8): I32x8 {
        let r = I32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i32x8(a: I32x8, indices: [8]usize): I32x8 {
        let r = I32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_i32x8(a: I32x8, lane: usize): i32 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_i32x8(a: I32x8, lane: usize, val: i32): I32x8 {
        let r = I32x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
    pub fn reverse_u32x8(a: U32x8): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u32x8(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u32x8(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u32x8(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u32x8(a: U32x8, b: U32x8): U32x8 {
        let r = U32x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u32x8(a: U32x8, indices: [8]usize): U32x8 {
        let r = U32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_u32x8(a: U32x8, lane: usize): u32 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_u32x8(a: U32x8, lane: usize, val: u32): U32x8 {
        let r = U32x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
    pub fn reverse_i32x16(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i32x16(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i32x16(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i32x16(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i32x16(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i32x16(a: I32x16, indices: [16]usize): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[indices[i] % 16];
        }
        return r;
    }
    pub fn extractLane_i32x16(a: I32x16, lane: usize): i32 {
        return a.v[lane % 16];
    }
    pub fn replaceLane_i32x16(a: I32x16, lane: usize, val: i32): I32x16 {
        let r = I32x16 { v: a.v };
        r.v[lane % 16] = val;
        return r;
    }
    pub fn reverse_u32x16(a: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[16 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u32x16(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u32x16(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u32x16(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u32x16(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let half: usize = 16 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u32x16(a: U32x16, indices: [16]usize): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[indices[i] % 16];
        }
        return r;
    }
    pub fn extractLane_u32x16(a: U32x16, lane: usize): u32 {
        return a.v[lane % 16];
    }
    pub fn replaceLane_u32x16(a: U32x16, lane: usize, val: u32): U32x16 {
        let r = U32x16 { v: a.v };
        r.v[lane % 16] = val;
        return r;
    }
    pub fn reverse_i64x2(a: I64x2): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i64x2(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i64x2(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i64x2(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i64x2(a: I64x2, b: I64x2): I64x2 {
        let r = I64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i64x2(a: I64x2, indices: [2]usize): I64x2 {
        let r = I64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            r.v[i] = a.v[indices[i] % 2];
        }
        return r;
    }
    pub fn extractLane_i64x2(a: I64x2, lane: usize): i64 {
        return a.v[lane % 2];
    }
    pub fn replaceLane_i64x2(a: I64x2, lane: usize, val: i64): I64x2 {
        let r = I64x2 { v: a.v };
        r.v[lane % 2] = val;
        return r;
    }
    pub fn reverse_u64x2(a: U64x2): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) { r.v[i] = a.v[2 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u64x2(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u64x2(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u64x2(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u64x2(a: U64x2, b: U64x2): U64x2 {
        let r = U64x2.zero();
        let half: usize = 2 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u64x2(a: U64x2, indices: [2]usize): U64x2 {
        let r = U64x2.zero();
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            r.v[i] = a.v[indices[i] % 2];
        }
        return r;
    }
    pub fn extractLane_u64x2(a: U64x2, lane: usize): u64 {
        return a.v[lane % 2];
    }
    pub fn replaceLane_u64x2(a: U64x2, lane: usize, val: u64): U64x2 {
        let r = U64x2 { v: a.v };
        r.v[lane % 2] = val;
        return r;
    }
    pub fn reverse_i64x4(a: I64x4): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i64x4(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i64x4(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i64x4(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i64x4(a: I64x4, b: I64x4): I64x4 {
        let r = I64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i64x4(a: I64x4, indices: [4]usize): I64x4 {
        let r = I64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_i64x4(a: I64x4, lane: usize): i64 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_i64x4(a: I64x4, lane: usize, val: i64): I64x4 {
        let r = I64x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_u64x4(a: U64x4): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[4 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u64x4(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u64x4(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u64x4(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u64x4(a: U64x4, b: U64x4): U64x4 {
        let r = U64x4.zero();
        let half: usize = 4 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u64x4(a: U64x4, indices: [4]usize): U64x4 {
        let r = U64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            r.v[i] = a.v[indices[i] % 4];
        }
        return r;
    }
    pub fn extractLane_u64x4(a: U64x4, lane: usize): u64 {
        return a.v[lane % 4];
    }
    pub fn replaceLane_u64x4(a: U64x4, lane: usize, val: u64): U64x4 {
        let r = U64x4 { v: a.v };
        r.v[lane % 4] = val;
        return r;
    }
    pub fn reverse_i64x8(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_i64x8(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_i64x8(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_i64x8(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_i64x8(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_i64x8(a: I64x8, indices: [8]usize): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_i64x8(a: I64x8, lane: usize): i64 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_i64x8(a: I64x8, lane: usize, val: i64): I64x8 {
        let r = I64x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
    pub fn reverse_u64x8(a: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[8 - 1 - i]; }
        return r;
    }
    pub fn interleaveLo_u64x8(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[i];
            r.v[i * 2 + 1] = b.v[i];
        }
        return r;
    }
    pub fn interleaveHi_u64x8(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i * 2] = a.v[half + i];
            r.v[i * 2 + 1] = b.v[half + i];
        }
        return r;
    }
    pub fn deinterleaveEven_u64x8(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2];
            r.v[half + i] = b.v[i * 2];
        }
        return r;
    }
    pub fn deinterleaveOdd_u64x8(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let half: usize = 8 / 2;
        let i: usize = 0;
        while (i < half) : (i += 1) {
            r.v[i] = a.v[i * 2 + 1];
            r.v[half + i] = b.v[i * 2 + 1];
        }
        return r;
    }
    pub fn permute_u64x8(a: U64x8, indices: [8]usize): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[indices[i] % 8];
        }
        return r;
    }
    pub fn extractLane_u64x8(a: U64x8, lane: usize): u64 {
        return a.v[lane % 8];
    }
    pub fn replaceLane_u64x8(a: U64x8, lane: usize, val: u64): U64x8 {
        let r = U64x8 { v: a.v };
        r.v[lane % 8] = val;
        return r;
    }
}
