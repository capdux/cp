// x86-64-v4 (AVX-512) 512-bit integer SIMD backend.
import { I16x32, I32x16, I64x8, I8x64, M16, M16x32, M32, M32x16, M64, M64x8, M8, M8x64, U16x32, U32x16, U64x8, U8x64 } from "./types.cp";

pub struct X86V4Int {
    pub static fn tryNew(): X86V4Int { return X86V4Int {}; }
    pub fn vectorizeWidthBytes(): usize { return 64; }

    // --- U8x64 (u8 x 64) ---
    pub fn splat_u8s(x: u8): U8x64 { return U8x64.splat(x); }
    pub fn zero_u8s(): U8x64 { return U8x64.zero(); }
    pub fn partialLoad_u8s(src: []const u8): U8x64 { return U8x64.loadSlice(src); }
    pub fn partialStore_u8s(dst: []u8, a: U8x64) { a.storeSlice(dst); }
    pub fn wrappingAdd_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_u8s(a: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_u8s(a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_u8s(a: U8x64, b: U8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_u8s(mask: M8x64, if_true: U8x64, if_false: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_u8s(a: U8x64, amount: u3): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_u8s(a: U8x64, amount: u3): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_u8s(a: U8x64): u8 {
        let acc: u8 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_u8s(a: U8x64): u8 {
        let acc: u8 = 1;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_u8s(a: U8x64): u8 {
        let acc: u8 = a.v[0];
        let i: usize = 1;
        while (i < 64) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_u8s(a: U8x64): u8 {
        let acc: u8 = a.v[0];
        let i: usize = 1;
        while (i < 64) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_u8s(a: U8x64): u8 {
        let acc: u8 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_u8s(a: U8x64, amount: usize): U8x64 {
        let r = U8x64.zero();
        let shift: usize = amount % 64;
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[(i + shift) % 64] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_u8s(a: U8x64, amount: usize): U8x64 {
        let r = U8x64.zero();
        let shift: usize = amount % 64;
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[(i + shift) % 64]; }
        return r;
    }
    // --- I8x64 (i8 x 64) ---
    pub fn splat_i8s(x: i8): I8x64 { return I8x64.splat(x); }
    pub fn zero_i8s(): I8x64 { return I8x64.zero(); }
    pub fn partialLoad_i8s(src: []const i8): I8x64 { return I8x64.loadSlice(src); }
    pub fn partialStore_i8s(dst: []i8, a: I8x64) { a.storeSlice(dst); }
    pub fn wrappingAdd_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_i8s(a: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_i8s(a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_i8s(a: I8x64, b: I8x64): M8x64 {
        let r = M8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = M8.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_i8s(mask: M8x64, if_true: I8x64, if_false: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_i8s(a: I8x64, amount: u3): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_i8s(a: I8x64, amount: u3): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_i8s(a: I8x64): i8 {
        let acc: i8 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_i8s(a: I8x64): i8 {
        let acc: i8 = 1;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_i8s(a: I8x64): i8 {
        let acc: i8 = a.v[0];
        let i: usize = 1;
        while (i < 64) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_i8s(a: I8x64): i8 {
        let acc: i8 = a.v[0];
        let i: usize = 1;
        while (i < 64) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_i8s(a: I8x64): i8 {
        let acc: i8 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_i8s(a: I8x64, amount: usize): I8x64 {
        let r = I8x64.zero();
        let shift: usize = amount % 64;
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[(i + shift) % 64] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_i8s(a: I8x64, amount: usize): I8x64 {
        let r = I8x64.zero();
        let shift: usize = amount % 64;
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = a.v[(i + shift) % 64]; }
        return r;
    }
    pub fn wrappingNeg_i8s(a: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn abs_i8s(a: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    // --- U16x32 (u16 x 32) ---
    pub fn splat_u16s(x: u16): U16x32 { return U16x32.splat(x); }
    pub fn zero_u16s(): U16x32 { return U16x32.zero(); }
    pub fn partialLoad_u16s(src: []const u16): U16x32 { return U16x32.loadSlice(src); }
    pub fn partialStore_u16s(dst: []u16, a: U16x32) { a.storeSlice(dst); }
    pub fn wrappingAdd_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_u16s(a: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_u16s(a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_u16s(a: U16x32, b: U16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_u16s(mask: M16x32, if_true: U16x32, if_false: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_u16s(a: U16x32, amount: u4): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_u16s(a: U16x32, amount: u4): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_u16s(a: U16x32): u16 {
        let acc: u16 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_u16s(a: U16x32): u16 {
        let acc: u16 = 1;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_u16s(a: U16x32): u16 {
        let acc: u16 = a.v[0];
        let i: usize = 1;
        while (i < 32) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_u16s(a: U16x32): u16 {
        let acc: u16 = a.v[0];
        let i: usize = 1;
        while (i < 32) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_u16s(a: U16x32): u16 {
        let acc: u16 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_u16s(a: U16x32, amount: usize): U16x32 {
        let r = U16x32.zero();
        let shift: usize = amount % 32;
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[(i + shift) % 32] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_u16s(a: U16x32, amount: usize): U16x32 {
        let r = U16x32.zero();
        let shift: usize = amount % 32;
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[(i + shift) % 32]; }
        return r;
    }
    // --- I16x32 (i16 x 32) ---
    pub fn splat_i16s(x: i16): I16x32 { return I16x32.splat(x); }
    pub fn zero_i16s(): I16x32 { return I16x32.zero(); }
    pub fn partialLoad_i16s(src: []const i16): I16x32 { return I16x32.loadSlice(src); }
    pub fn partialStore_i16s(dst: []i16, a: I16x32) { a.storeSlice(dst); }
    pub fn wrappingAdd_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_i16s(a: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_i16s(a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_i16s(a: I16x32, b: I16x32): M16x32 {
        let r = M16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = M16.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_i16s(mask: M16x32, if_true: I16x32, if_false: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_i16s(a: I16x32, amount: u4): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_i16s(a: I16x32, amount: u4): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_i16s(a: I16x32): i16 {
        let acc: i16 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_i16s(a: I16x32): i16 {
        let acc: i16 = 1;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_i16s(a: I16x32): i16 {
        let acc: i16 = a.v[0];
        let i: usize = 1;
        while (i < 32) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_i16s(a: I16x32): i16 {
        let acc: i16 = a.v[0];
        let i: usize = 1;
        while (i < 32) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_i16s(a: I16x32): i16 {
        let acc: i16 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_i16s(a: I16x32, amount: usize): I16x32 {
        let r = I16x32.zero();
        let shift: usize = amount % 32;
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[(i + shift) % 32] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_i16s(a: I16x32, amount: usize): I16x32 {
        let r = I16x32.zero();
        let shift: usize = amount % 32;
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = a.v[(i + shift) % 32]; }
        return r;
    }
    pub fn wrappingNeg_i16s(a: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn abs_i16s(a: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    // --- U32x16 (u32 x 16) ---
    pub fn splat_u32s(x: u32): U32x16 { return U32x16.splat(x); }
    pub fn zero_u32s(): U32x16 { return U32x16.zero(); }
    pub fn partialLoad_u32s(src: []const u32): U32x16 { return U32x16.loadSlice(src); }
    pub fn partialStore_u32s(dst: []u32, a: U32x16) { a.storeSlice(dst); }
    pub fn wrappingAdd_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_u32s(a: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_u32s(a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_u32s(a: U32x16, b: U32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_u32s(mask: M32x16, if_true: U32x16, if_false: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_u32s(a: U32x16, amount: u5): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_u32s(a: U32x16, amount: u5): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_u32s(a: U32x16): u32 {
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_u32s(a: U32x16): u32 {
        let acc: u32 = 1;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_u32s(a: U32x16): u32 {
        let acc: u32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_u32s(a: U32x16): u32 {
        let acc: u32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_u32s(a: U32x16): u32 {
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_u32s(a: U32x16, amount: usize): U32x16 {
        let r = U32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[(i + shift) % 16] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_u32s(a: U32x16, amount: usize): U32x16 {
        let r = U32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[(i + shift) % 16]; }
        return r;
    }
    // --- I32x16 (i32 x 16) ---
    pub fn splat_i32s(x: i32): I32x16 { return I32x16.splat(x); }
    pub fn zero_i32s(): I32x16 { return I32x16.zero(); }
    pub fn partialLoad_i32s(src: []const i32): I32x16 { return I32x16.loadSlice(src); }
    pub fn partialStore_i32s(dst: []i32, a: I32x16) { a.storeSlice(dst); }
    pub fn wrappingAdd_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_i32s(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_i32s(a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_i32s(a: I32x16, b: I32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = M32.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_i32s(mask: M32x16, if_true: I32x16, if_false: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_i32s(a: I32x16, amount: u5): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_i32s(a: I32x16, amount: u5): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_i32s(a: I32x16): i32 {
        let acc: i32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_i32s(a: I32x16): i32 {
        let acc: i32 = 1;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_i32s(a: I32x16): i32 {
        let acc: i32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_i32s(a: I32x16): i32 {
        let acc: i32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_i32s(a: I32x16): i32 {
        let acc: i32 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_i32s(a: I32x16, amount: usize): I32x16 {
        let r = I32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[(i + shift) % 16] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_i32s(a: I32x16, amount: usize): I32x16 {
        let r = I32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[(i + shift) % 16]; }
        return r;
    }
    pub fn wrappingNeg_i32s(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn abs_i32s(a: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
    // --- U64x8 (u64 x 8) ---
    pub fn splat_u64s(x: u64): U64x8 { return U64x8.splat(x); }
    pub fn zero_u64s(): U64x8 { return U64x8.zero(); }
    pub fn partialLoad_u64s(src: []const u64): U64x8 { return U64x8.loadSlice(src); }
    pub fn partialStore_u64s(dst: []u64, a: U64x8) { a.storeSlice(dst); }
    pub fn wrappingAdd_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_u64s(a: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_u64s(a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_u64s(a: U64x8, b: U64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_u64s(mask: M64x8, if_true: U64x8, if_false: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_u64s(a: U64x8, amount: u6): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_u64s(a: U64x8, amount: u6): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_u64s(a: U64x8): u64 {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_u64s(a: U64x8): u64 {
        let acc: u64 = 1;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_u64s(a: U64x8): u64 {
        let acc: u64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_u64s(a: U64x8): u64 {
        let acc: u64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_u64s(a: U64x8): u64 {
        let acc: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_u64s(a: U64x8, amount: usize): U64x8 {
        let r = U64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[(i + shift) % 8] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_u64s(a: U64x8, amount: usize): U64x8 {
        let r = U64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[(i + shift) % 8]; }
        return r;
    }
    // --- I64x8 (i64 x 8) ---
    pub fn splat_i64s(x: i64): I64x8 { return I64x8.splat(x); }
    pub fn zero_i64s(): I64x8 { return I64x8.zero(); }
    pub fn partialLoad_i64s(src: []const i64): I64x8 { return I64x8.loadSlice(src); }
    pub fn partialStore_i64s(dst: []i64, a: I64x8) { a.storeSlice(dst); }
    pub fn wrappingAdd_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +% b.v[i]; }
        return r;
    }
    pub fn wrappingSub_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -% b.v[i]; }
        return r;
    }
    pub fn wrappingMul_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] *% b.v[i]; }
        return r;
    }
    pub fn saturatingAdd_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] +| b.v[i]; }
        return r;
    }
    pub fn saturatingSub_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] -| b.v[i]; }
        return r;
    }
    pub fn and_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] & b.v[i]; }
        return r;
    }
    pub fn or_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] | b.v[i]; }
        return r;
    }
    pub fn xor_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] ^ b.v[i]; }
        return r;
    }
    pub fn andNot_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = (~a.v[i]) & b.v[i]; }
        return r;
    }
    pub fn not_i64s(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = ~a.v[i]; }
        return r;
    }
    pub fn min_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn max_i64s(a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] }; }
        return r;
    }
    pub fn equal_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] == b.v[i]); }
        return r;
    }
    pub fn notEqual_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] != b.v[i]); }
        return r;
    }
    pub fn lessThan_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] < b.v[i]); }
        return r;
    }
    pub fn lessThanOrEqual_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] <= b.v[i]); }
        return r;
    }
    pub fn greaterThan_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] > b.v[i]); }
        return r;
    }
    pub fn greaterThanOrEqual_i64s(a: I64x8, b: I64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = M64.new(a.v[i] >= b.v[i]); }
        return r;
    }
    pub fn select_i64s(mask: M64x8, if_true: I64x8, if_false: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] }; }
        return r;
    }
    pub fn shl_i64s(a: I64x8, amount: u6): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] << amount; }
        return r;
    }
    pub fn shr_i64s(a: I64x8, amount: u6): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i] >> amount; }
        return r;
    }
    pub fn reduceSum_i64s(a: I64x8): i64 {
        let acc: i64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc +% a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_i64s(a: I64x8): i64 {
        let acc: i64 = 1;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc *% a.v[i]; }
        return acc;
    }
    pub fn reduceMin_i64s(a: I64x8): i64 {
        let acc: i64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_i64s(a: I64x8): i64 {
        let acc: i64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceXor_i64s(a: I64x8): i64 {
        let acc: i64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc ^= a.v[i]; }
        return acc;
    }
    pub fn rotateRight_i64s(a: I64x8, amount: usize): I64x8 {
        let r = I64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[(i + shift) % 8] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_i64s(a: I64x8, amount: usize): I64x8 {
        let r = I64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[(i + shift) % 8]; }
        return r;
    }
    pub fn wrappingNeg_i64s(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = 0 -% a.v[i]; }
        return r;
    }
    pub fn abs_i64s(a: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = if (a.v[i] < 0) { 0 -% a.v[i] } else { a.v[i] }; }
        return r;
    }
}
