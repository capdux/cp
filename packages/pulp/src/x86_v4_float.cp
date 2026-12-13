// x86-64-v4 (AVX-512) 512-bit float/complex SIMD backend.
import { C32, C32x8, C64, C64x4, F32x16, F64x8, M32, M32x16, M64, M64x8 } from "./types.cp";

pub struct X86V4Float {
    pub static fn tryNew(): X86V4Float { return X86V4Float {}; }
    pub fn vectorizeWidthBytes(): usize { return 64; }
    pub fn f32Lanes(): usize { return 16; }
    pub fn f64Lanes(): usize { return 8; }

    // --- F32x16 (f32 x 16) ---
    pub fn splat_f32s(x: f32): F32x16 { return F32x16.splat(x); }
    pub fn zero_f32s(): F32x16 { return F32x16.zero(); }
    pub fn partialLoad_f32s(src: []const f32): F32x16 { return F32x16.loadSlice(src); }
    pub fn partialStore_f32s(dst: []f32, a: F32x16) { a.storeSlice(dst); }
    pub fn add_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[i] + b.v[i];
        }
        return r;
    }
    pub fn sub_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[i] - b.v[i];
        }
        return r;
    }
    pub fn mul_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[i] * b.v[i];
        }
        return r;
    }
    pub fn div_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[i] / b.v[i];
        }
        return r;
    }
    pub fn neg_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = -a.v[i];
        }
        return r;
    }
    pub fn abs_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @abs(a.v[i]);
        }
        return r;
    }
    pub fn sqrt_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @sqrt(a.v[i]);
        }
        return r;
    }
    pub fn floor_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @floor(a.v[i]);
        }
        return r;
    }
    pub fn ceil_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @ceil(a.v[i]);
        }
        return r;
    }
    pub fn round_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @round(a.v[i]);
        }
        return r;
    }
    pub fn trunc_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @trunc(a.v[i]);
        }
        return r;
    }
    pub fn recip_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = 1.0 / a.v[i];
        }
        return r;
    }
    pub fn rsqrt_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = 1.0 / @sqrt(a.v[i]);
        }
        return r;
    }
    pub fn square_f32s(a: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = a.v[i] * a.v[i];
        }
        return r;
    }
    pub fn mulAdd_f32s(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @mulAdd(f32, a.v[i], b.v[i], c.v[i]);
        }
        return r;
    }
    pub fn mulSub_f32s(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @mulAdd(f32, a.v[i], b.v[i], -c.v[i]);
        }
        return r;
    }
    pub fn negMulAdd_f32s(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], c.v[i]);
        }
        return r;
    }
    pub fn negMulSub_f32s(a: F32x16, b: F32x16, c: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = @mulAdd(f32, -a.v[i], b.v[i], -c.v[i]);
        }
        return r;
    }
    pub fn clamp_f32s(x: F32x16, lo: F32x16, hi: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let v: f32 = if (x.v[i] < lo.v[i]) { lo.v[i] } else { x.v[i] };
            r.v[i] = if (v > hi.v[i]) { hi.v[i] } else { v };
        }
        return r;
    }
    pub fn copysign_f32s(mag: F32x16, sgn: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let m: f32 = @abs(mag.v[i]);
            r.v[i] = if (sgn.v[i] < 0.0) { -m } else { m };
        }
        return r;
    }
    pub fn min_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
        }
        return r;
    }
    pub fn max_f32s(a: F32x16, b: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
        }
        return r;
    }
    pub fn equal_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] == b.v[i]);
        }
        return r;
    }
    pub fn notEqual_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] != b.v[i]);
        }
        return r;
    }
    pub fn lessThan_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] < b.v[i]);
        }
        return r;
    }
    pub fn lessThanOrEqual_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] <= b.v[i]);
        }
        return r;
    }
    pub fn greaterThan_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] > b.v[i]);
        }
        return r;
    }
    pub fn greaterThanOrEqual_f32s(a: F32x16, b: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] >= b.v[i]);
        }
        return r;
    }
    pub fn isNan_f32s(a: F32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = M32.new(a.v[i] != a.v[i]);
        }
        return r;
    }
    pub fn select_f32s(mask: M32x16, if_true: F32x16, if_false: F32x16): F32x16 {
        let r = F32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] };
        }
        return r;
    }
    pub fn reduceSum_f32s(a: F32x16): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_f32s(a: F32x16): f32 {
        let acc: f32 = 1.0;
        let i: usize = 0;
        while (i < 16) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn reduceMin_f32s(a: F32x16): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_f32s(a: F32x16): f32 {
        let acc: f32 = a.v[0];
        let i: usize = 1;
        while (i < 16) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceAbsMax_f32s(a: F32x16): f32 {
        let acc: f32 = @abs(a.v[0]);
        let i: usize = 1;
        while (i < 16) : (i += 1) {
            let v: f32 = @abs(a.v[i]);
            if (v > acc) { acc = v; }
        }
        return acc;
    }
    pub fn rotateRight_f32s(a: F32x16, amount: usize): F32x16 {
        let r = F32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[(i + shift) % 16] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_f32s(a: F32x16, amount: usize): F32x16 {
        let r = F32x16.zero();
        let shift: usize = amount % 16;
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[(i + shift) % 16]; }
        return r;
    }
    pub fn and_m32s(a: M32x16, b: M32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i].bitAnd(b.v[i]); }
        return r;
    }
    pub fn or_m32s(a: M32x16, b: M32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i].bitOr(b.v[i]); }
        return r;
    }
    pub fn xor_m32s(a: M32x16, b: M32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i].bitXor(b.v[i]); }
        return r;
    }
    pub fn not_m32s(a: M32x16): M32x16 {
        let r = M32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) { r.v[i] = a.v[i].not(); }
        return r;
    }
    pub fn any_m32s(a: M32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) { if (a.v[i].isValid()) { return true; } }
        return false;
    }
    pub fn all_m32s(a: M32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) { if (!a.v[i].isValid()) { return false; } }
        return true;
    }
    // --- F64x8 (f64 x 8) ---
    pub fn splat_f64s(x: f64): F64x8 { return F64x8.splat(x); }
    pub fn zero_f64s(): F64x8 { return F64x8.zero(); }
    pub fn partialLoad_f64s(src: []const f64): F64x8 { return F64x8.loadSlice(src); }
    pub fn partialStore_f64s(dst: []f64, a: F64x8) { a.storeSlice(dst); }
    pub fn add_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[i] + b.v[i];
        }
        return r;
    }
    pub fn sub_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[i] - b.v[i];
        }
        return r;
    }
    pub fn mul_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[i] * b.v[i];
        }
        return r;
    }
    pub fn div_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[i] / b.v[i];
        }
        return r;
    }
    pub fn neg_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = -a.v[i];
        }
        return r;
    }
    pub fn abs_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @abs(a.v[i]);
        }
        return r;
    }
    pub fn sqrt_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @sqrt(a.v[i]);
        }
        return r;
    }
    pub fn floor_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @floor(a.v[i]);
        }
        return r;
    }
    pub fn ceil_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @ceil(a.v[i]);
        }
        return r;
    }
    pub fn round_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @round(a.v[i]);
        }
        return r;
    }
    pub fn trunc_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @trunc(a.v[i]);
        }
        return r;
    }
    pub fn recip_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = 1.0 / a.v[i];
        }
        return r;
    }
    pub fn rsqrt_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = 1.0 / @sqrt(a.v[i]);
        }
        return r;
    }
    pub fn square_f64s(a: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = a.v[i] * a.v[i];
        }
        return r;
    }
    pub fn mulAdd_f64s(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @mulAdd(f64, a.v[i], b.v[i], c.v[i]);
        }
        return r;
    }
    pub fn mulSub_f64s(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @mulAdd(f64, a.v[i], b.v[i], -c.v[i]);
        }
        return r;
    }
    pub fn negMulAdd_f64s(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], c.v[i]);
        }
        return r;
    }
    pub fn negMulSub_f64s(a: F64x8, b: F64x8, c: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = @mulAdd(f64, -a.v[i], b.v[i], -c.v[i]);
        }
        return r;
    }
    pub fn clamp_f64s(x: F64x8, lo: F64x8, hi: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let v: f64 = if (x.v[i] < lo.v[i]) { lo.v[i] } else { x.v[i] };
            r.v[i] = if (v > hi.v[i]) { hi.v[i] } else { v };
        }
        return r;
    }
    pub fn copysign_f64s(mag: F64x8, sgn: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let m: f64 = @abs(mag.v[i]);
            r.v[i] = if (sgn.v[i] < 0.0) { -m } else { m };
        }
        return r;
    }
    pub fn min_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = if (a.v[i] < b.v[i]) { a.v[i] } else { b.v[i] };
        }
        return r;
    }
    pub fn max_f64s(a: F64x8, b: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = if (a.v[i] > b.v[i]) { a.v[i] } else { b.v[i] };
        }
        return r;
    }
    pub fn equal_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] == b.v[i]);
        }
        return r;
    }
    pub fn notEqual_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] != b.v[i]);
        }
        return r;
    }
    pub fn lessThan_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] < b.v[i]);
        }
        return r;
    }
    pub fn lessThanOrEqual_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] <= b.v[i]);
        }
        return r;
    }
    pub fn greaterThan_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] > b.v[i]);
        }
        return r;
    }
    pub fn greaterThanOrEqual_f64s(a: F64x8, b: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] >= b.v[i]);
        }
        return r;
    }
    pub fn isNan_f64s(a: F64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = M64.new(a.v[i] != a.v[i]);
        }
        return r;
    }
    pub fn select_f64s(mask: M64x8, if_true: F64x8, if_false: F64x8): F64x8 {
        let r = F64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            r.v[i] = if (mask.v[i].isValid()) { if_true.v[i] } else { if_false.v[i] };
        }
        return r;
    }
    pub fn reduceSum_f64s(a: F64x8): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc += a.v[i]; }
        return acc;
    }
    pub fn reduceProduct_f64s(a: F64x8): f64 {
        let acc: f64 = 1.0;
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc *= a.v[i]; }
        return acc;
    }
    pub fn reduceMin_f64s(a: F64x8): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] < acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceMax_f64s(a: F64x8): f64 {
        let acc: f64 = a.v[0];
        let i: usize = 1;
        while (i < 8) : (i += 1) { if (a.v[i] > acc) { acc = a.v[i]; } }
        return acc;
    }
    pub fn reduceAbsMax_f64s(a: F64x8): f64 {
        let acc: f64 = @abs(a.v[0]);
        let i: usize = 1;
        while (i < 8) : (i += 1) {
            let v: f64 = @abs(a.v[i]);
            if (v > acc) { acc = v; }
        }
        return acc;
    }
    pub fn rotateRight_f64s(a: F64x8, amount: usize): F64x8 {
        let r = F64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[(i + shift) % 8] = a.v[i]; }
        return r;
    }
    pub fn rotateLeft_f64s(a: F64x8, amount: usize): F64x8 {
        let r = F64x8.zero();
        let shift: usize = amount % 8;
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[(i + shift) % 8]; }
        return r;
    }
    pub fn and_m64s(a: M64x8, b: M64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].bitAnd(b.v[i]); }
        return r;
    }
    pub fn or_m64s(a: M64x8, b: M64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].bitOr(b.v[i]); }
        return r;
    }
    pub fn xor_m64s(a: M64x8, b: M64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].bitXor(b.v[i]); }
        return r;
    }
    pub fn not_m64s(a: M64x8): M64x8 {
        let r = M64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].not(); }
        return r;
    }
    pub fn any_m64s(a: M64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) { if (a.v[i].isValid()) { return true; } }
        return false;
    }
    pub fn all_m64s(a: M64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) { if (!a.v[i].isValid()) { return false; } }
        return true;
    }
    // --- C32x8 (C32 x 8) ---
    pub fn splat_c32s(x: C32): C32x8 { return C32x8.splat(x); }
    pub fn zero_c32s(): C32x8 { return C32x8.zero(); }
    pub fn partialLoad_c32s(src: []const C32): C32x8 { return C32x8.loadSlice(src); }
    pub fn partialStore_c32s(dst: []C32, a: C32x8) { a.storeSlice(dst); }
    pub fn add_c32s(a: C32x8, b: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].add(b.v[i]); }
        return r;
    }
    pub fn sub_c32s(a: C32x8, b: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].sub(b.v[i]); }
        return r;
    }
    pub fn mul_c32s(a: C32x8, b: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].mul(b.v[i]); }
        return r;
    }
    pub fn conjMul_c32s(a: C32x8, b: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].conjMul(b.v[i]); }
        return r;
    }
    pub fn conj_c32s(a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].conj(); }
        return r;
    }
    pub fn neg_c32s(a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].neg(); }
        return r;
    }
    pub fn swapReIm_c32s(a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = C32.new(a.v[i].im, a.v[i].re); }
        return r;
    }
    pub fn mulByI_c32s(a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = C32.new(-a.v[i].im, a.v[i].re); }
        return r;
    }
    pub fn mulByNegI_c32s(a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = C32.new(a.v[i].im, -a.v[i].re); }
        return r;
    }
    pub fn mulAdd_c32s(a: C32x8, b: C32x8, c: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].mulAdd(b.v[i], c.v[i]); }
        return r;
    }
    pub fn conjMulAdd_c32s(a: C32x8, b: C32x8, c: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].conjMulAdd(b.v[i], c.v[i]); }
        return r;
    }
    pub fn scale_c32s(s: f32, a: C32x8): C32x8 {
        let r = C32x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { r.v[i] = a.v[i].scale(s); }
        return r;
    }
    pub fn reduceSum_c32s(a: C32x8): C32 {
        let acc = C32.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) { acc = acc.add(a.v[i]); }
        return acc;
    }
    // --- C64x4 (C64 x 4) ---
    pub fn splat_c64s(x: C64): C64x4 { return C64x4.splat(x); }
    pub fn zero_c64s(): C64x4 { return C64x4.zero(); }
    pub fn partialLoad_c64s(src: []const C64): C64x4 { return C64x4.loadSlice(src); }
    pub fn partialStore_c64s(dst: []C64, a: C64x4) { a.storeSlice(dst); }
    pub fn add_c64s(a: C64x4, b: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].add(b.v[i]); }
        return r;
    }
    pub fn sub_c64s(a: C64x4, b: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].sub(b.v[i]); }
        return r;
    }
    pub fn mul_c64s(a: C64x4, b: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].mul(b.v[i]); }
        return r;
    }
    pub fn conjMul_c64s(a: C64x4, b: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].conjMul(b.v[i]); }
        return r;
    }
    pub fn conj_c64s(a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].conj(); }
        return r;
    }
    pub fn neg_c64s(a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].neg(); }
        return r;
    }
    pub fn swapReIm_c64s(a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = C64.new(a.v[i].im, a.v[i].re); }
        return r;
    }
    pub fn mulByI_c64s(a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = C64.new(-a.v[i].im, a.v[i].re); }
        return r;
    }
    pub fn mulByNegI_c64s(a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = C64.new(a.v[i].im, -a.v[i].re); }
        return r;
    }
    pub fn mulAdd_c64s(a: C64x4, b: C64x4, c: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].mulAdd(b.v[i], c.v[i]); }
        return r;
    }
    pub fn conjMulAdd_c64s(a: C64x4, b: C64x4, c: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].conjMulAdd(b.v[i], c.v[i]); }
        return r;
    }
    pub fn scale_c64s(s: f64, a: C64x4): C64x4 {
        let r = C64x4.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { r.v[i] = a.v[i].scale(s); }
        return r;
    }
    pub fn reduceSum_c64s(a: C64x4): C64 {
        let acc = C64.zero();
        let i: usize = 0;
        while (i < 4) : (i += 1) { acc = acc.add(a.v[i]); }
        return acc;
    }
}
