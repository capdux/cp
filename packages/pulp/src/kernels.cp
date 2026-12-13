// High-level SIMD-dispatched numerical kernels (dot, axpy, scale, sum, normL2, complexDot).
// Dispatches across Scalar, X86V1, X86V2, X86V3 (AVX2), X86V4 (AVX-512), NEON, and WASM SIMD128.

import { C32, C64, F32x4, F64x2, F32x8, F64x4, F32x16, F64x8, C64x1, C64x2, C64x4 } from "./types.cp";
import { Arch, ArchKind, SimdSliceSplit } from "./cpu_detect.cp";
import { X86V1Float } from "./x86_v1_float.cp";
import { X86V3Float } from "./x86_v3_float.cp";
import { X86V4Float } from "./x86_v4_float.cp";
import { NeonFloat } from "./aarch64_neon_float.cp";

/// Compute `sum(a[i] * b[i])` for `f64` slices using the best detected SIMD register width.
pub fn dotF64(arch: Arch, a: []const f64, b: []const f64): f64 {
    let n: usize = if (a.len < b.len) { a.len } else { b.len };
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F64x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                acc = s.mulAdd_f64s(va, vb, acc);
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f64, a[t], b[t], total); }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = F64x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                acc = s.mulAdd_f64s(va, vb, acc);
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f64, a[t], b[t], total); }
            return total;
        },
        .X86V1, .X86V2, .Aarch64Neon, .WasmSimd128 => {
            let s = X86V1Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 2);
            let acc = F64x2.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 2;
                let va = s.partialLoad_f64s(a[off .. off + 2]);
                let vb = s.partialLoad_f64s(b[off .. off + 2]);
                acc = s.mulAdd_f64s(va, vb, acc);
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f64, a[t], b[t], total); }
            return total;
        },
        .Scalar => {
            let total: f64 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total = @mulAdd(f64, a[i], b[i], total); }
            return total;
        },
    }
}

/// Compute `sum(a[i] * b[i])` for `f32` slices using the best detected SIMD register width.
pub fn dotF32(arch: Arch, a: []const f32, b: []const f32): f32 {
    let n: usize = if (a.len < b.len) { a.len } else { b.len };
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = F32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                acc = s.mulAdd_f32s(va, vb, acc);
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f32, a[t], b[t], total); }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                acc = s.mulAdd_f32s(va, vb, acc);
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f32, a[t], b[t], total); }
            return total;
        },
        else => {
            let s = NeonFloat.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = F32x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f32s(a[off .. off + 4]);
                let vb = s.partialLoad_f32s(b[off .. off + 4]);
                acc = s.mulAdd_f32s(va, vb, acc);
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = @mulAdd(f32, a[t], b[t], total); }
            return total;
        },
    }
}

/// Compute `y[i] = alpha * x[i] + y[i]` (AXPY) in-place on `f64` slices.
pub fn axpyF64(arch: Arch, alpha: f64, x: []const f64, y: []f64) {
    let n: usize = if (x.len < y.len) { x.len } else { y.len };
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let va = s.splat_f64s(alpha);
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let vx = s.partialLoad_f64s(x[off .. off + 8]);
                let vy = s.partialLoad_f64s(y[off .. off + 8]);
                let res = s.mulAdd_f64s(va, vx, vy);
                s.partialStore_f64s(y[off .. off + 8], res);
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { y[t] = @mulAdd(f64, alpha, x[t], y[t]); }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let va = s.splat_f64s(alpha);
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let vx = s.partialLoad_f64s(x[off .. off + 4]);
                let vy = s.partialLoad_f64s(y[off .. off + 4]);
                let res = s.mulAdd_f64s(va, vx, vy);
                s.partialStore_f64s(y[off .. off + 4], res);
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { y[t] = @mulAdd(f64, alpha, x[t], y[t]); }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { y[i] = @mulAdd(f64, alpha, x[i], y[i]); }
        },
    }
}

/// Scale `x[i] *= alpha` in-place on `f64` slices.
pub fn scaleF64(arch: Arch, alpha: f64, x: []f64) {
    let n: usize = x.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let va = s.splat_f64s(alpha);
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let vx = s.partialLoad_f64s(x[off .. off + 8]);
                s.partialStore_f64s(x[off .. off + 8], s.mul_f64s(va, vx));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { x[t] *= alpha; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let va = s.splat_f64s(alpha);
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let vx = s.partialLoad_f64s(x[off .. off + 4]);
                s.partialStore_f64s(x[off .. off + 4], s.mul_f64s(va, vx));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { x[t] *= alpha; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { x[i] *= alpha; }
        },
    }
}

/// Compute Euclidean L2 norm `sqrt(dot(x, x))`.
pub fn normL2F64(arch: Arch, x: []const f64): f64 {
    return @sqrt(dotF64(arch, x, x));
}

/// Compute complex inner product `sum(conj(a[i]) * b[i])` for `C64` slices.
pub fn complexConjDotC64(arch: Arch, a: []const C64, b: []const C64): C64 {
    let n: usize = if (a.len < b.len) { a.len } else { b.len };
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = C64x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_c64s(a[off .. off + 4]);
                let vb = s.partialLoad_c64s(b[off .. off + 4]);
                acc = s.conjMulAdd_c64s(va, vb, acc);
            }
            let total = s.reduceSum_c64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = a[t].conjMulAdd(b[t], total); }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 2);
            let acc = C64x2.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 2;
                let va = s.partialLoad_c64s(a[off .. off + 2]);
                let vb = s.partialLoad_c64s(b[off .. off + 2]);
                acc = s.conjMulAdd_c64s(va, vb, acc);
            }
            let total = s.reduceSum_c64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = a[t].conjMulAdd(b[t], total); }
            return total;
        },
        else => {
            let total = C64.zero();
            let i: usize = 0;
            while (i < n) : (i += 1) { total = a[i].conjMulAdd(b[i], total); }
            return total;
        },
    }
}
