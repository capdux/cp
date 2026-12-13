// SIMD-dispatched BLAS Level-1 & ML elementwise kernels across f64, f32, C64, C32, i32, u32.
import { C32, C64, F32x4, F64x2, F32x8, F64x4, F32x16, F64x8, I32x4, I32x8, I32x16, U32x4, U32x8, U32x16 } from "./types.cp";
import { Arch, SimdSliceSplit } from "./cpu_detect.cp";
import { X86V3Float } from "./x86_v3_float.cp";
import { X86V4Float } from "./x86_v4_float.cp";
import { X86V3Int } from "./x86_v3_int.cp";
import { X86V4Int } from "./x86_v4_int.cp";

pub fn addSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.add_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] + b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.add_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] + b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] + b[i]; }
        },
    }
}

pub fn subSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.sub_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] - b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.sub_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] - b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] - b[i]; }
        },
    }
}

pub fn mulSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.mul_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] * b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.mul_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] * b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] * b[i]; }
        },
    }
}

pub fn divSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.div_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] / b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.div_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] / b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] / b[i]; }
        },
    }
}

pub fn minSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.min_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] < b[t]) { a[t] } else { b[t] }; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.min_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] < b[t]) { a[t] } else { b[t] }; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = if (a[i] < b[i]) { a[i] } else { b[i] }; }
        },
    }
}

pub fn maxSlicesF64(arch: Arch, a: []const f64, b: []const f64, dst: []f64) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f64s(a[off .. off + 8]);
                let vb = s.partialLoad_f64s(b[off .. off + 8]);
                s.partialStore_f64s(dst[off .. off + 8], s.max_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] > b[t]) { a[t] } else { b[t] }; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let va = s.partialLoad_f64s(a[off .. off + 4]);
                let vb = s.partialLoad_f64s(b[off .. off + 4]);
                s.partialStore_f64s(dst[off .. off + 4], s.max_f64s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] > b[t]) { a[t] } else { b[t] }; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = if (a[i] > b[i]) { a[i] } else { b[i] }; }
        },
    }
}

pub fn sumF64(arch: Arch, a: []const f64): f64 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F64x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.add_f64s(acc, s.partialLoad_f64s(a[off .. off + 8]));
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += a[t]; }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = F64x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                acc = s.add_f64s(acc, s.partialLoad_f64s(a[off .. off + 4]));
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += a[t]; }
            return total;
        },
        else => {
            let total: f64 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total += a[i]; }
            return total;
        },
    }
}

pub fn absMaxF64(arch: Arch, a: []const f64): f64 {
    if (a.len == 0) { return 0.0; }
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F64x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.max_f64s(acc, s.abs_f64s(s.partialLoad_f64s(a[off .. off + 8])));
            }
            let best: f64 = s.reduceMax_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { let v: f64 = @abs(a[t]); if (v > best) { best = v; } }
            return best;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = F64x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                acc = s.max_f64s(acc, s.abs_f64s(s.partialLoad_f64s(a[off .. off + 4])));
            }
            let best: f64 = s.reduceMax_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { let v: f64 = @abs(a[t]); if (v > best) { best = v; } }
            return best;
        },
        else => {
            let best: f64 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { let v: f64 = @abs(a[i]); if (v > best) { best = v; } }
            return best;
        },
    }
}

pub fn reluF64(arch: Arch, x: []f64) {
    let n: usize = x.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let z = F64x8.zero();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let vx = s.partialLoad_f64s(x[off .. off + 8]);
                s.partialStore_f64s(x[off .. off + 8], s.max_f64s(vx, z));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { if (x[t] < 0.0) { x[t] = 0.0; } }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let z = F64x4.zero();
            let sp = SimdSliceSplit.compute(n, 4);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                let vx = s.partialLoad_f64s(x[off .. off + 4]);
                s.partialStore_f64s(x[off .. off + 4], s.max_f64s(vx, z));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { if (x[t] < 0.0) { x[t] = 0.0; } }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { if (x[i] < 0.0) { x[i] = 0.0; } }
        },
    }
}

pub fn normL1F64(arch: Arch, a: []const f64): f64 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F64x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.add_f64s(acc, s.abs_f64s(s.partialLoad_f64s(a[off .. off + 8])));
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += @abs(a[t]); }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 4);
            let acc = F64x4.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 4;
                acc = s.add_f64s(acc, s.abs_f64s(s.partialLoad_f64s(a[off .. off + 4])));
            }
            let total: f64 = s.reduceSum_f64s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += @abs(a[t]); }
            return total;
        },
        else => {
            let total: f64 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total += @abs(a[i]); }
            return total;
        },
    }
}

pub fn addSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.add_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] + b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.add_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] + b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] + b[i]; }
        },
    }
}

pub fn subSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.sub_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] - b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.sub_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] - b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] - b[i]; }
        },
    }
}

pub fn mulSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.mul_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] * b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.mul_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] * b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] * b[i]; }
        },
    }
}

pub fn divSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.div_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] / b[t]; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.div_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = a[t] / b[t]; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = a[i] / b[i]; }
        },
    }
}

pub fn minSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.min_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] < b[t]) { a[t] } else { b[t] }; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.min_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] < b[t]) { a[t] } else { b[t] }; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = if (a[i] < b[i]) { a[i] } else { b[i] }; }
        },
    }
}

pub fn maxSlicesF32(arch: Arch, a: []const f32, b: []const f32, dst: []f32) {
    let n: usize = a.len;
    if (b.len < n) { n = b.len; }
    if (dst.len < n) { n = dst.len; }
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let va = s.partialLoad_f32s(a[off .. off + 16]);
                let vb = s.partialLoad_f32s(b[off .. off + 16]);
                s.partialStore_f32s(dst[off .. off + 16], s.max_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] > b[t]) { a[t] } else { b[t] }; }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let va = s.partialLoad_f32s(a[off .. off + 8]);
                let vb = s.partialLoad_f32s(b[off .. off + 8]);
                s.partialStore_f32s(dst[off .. off + 8], s.max_f32s(va, vb));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { dst[t] = if (a[t] > b[t]) { a[t] } else { b[t] }; }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { dst[i] = if (a[i] > b[i]) { a[i] } else { b[i] }; }
        },
    }
}

pub fn sumF32(arch: Arch, a: []const f32): f32 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = F32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                acc = s.add_f32s(acc, s.partialLoad_f32s(a[off .. off + 16]));
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += a[t]; }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.add_f32s(acc, s.partialLoad_f32s(a[off .. off + 8]));
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += a[t]; }
            return total;
        },
        else => {
            let total: f32 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total += a[i]; }
            return total;
        },
    }
}

pub fn absMaxF32(arch: Arch, a: []const f32): f32 {
    if (a.len == 0) { return 0.0; }
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = F32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                acc = s.max_f32s(acc, s.abs_f32s(s.partialLoad_f32s(a[off .. off + 16])));
            }
            let best: f32 = s.reduceMax_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { let v: f32 = @abs(a[t]); if (v > best) { best = v; } }
            return best;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.max_f32s(acc, s.abs_f32s(s.partialLoad_f32s(a[off .. off + 8])));
            }
            let best: f32 = s.reduceMax_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { let v: f32 = @abs(a[t]); if (v > best) { best = v; } }
            return best;
        },
        else => {
            let best: f32 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { let v: f32 = @abs(a[i]); if (v > best) { best = v; } }
            return best;
        },
    }
}

pub fn reluF32(arch: Arch, x: []f32) {
    let n: usize = x.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let z = F32x16.zero();
            let sp = SimdSliceSplit.compute(n, 16);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                let vx = s.partialLoad_f32s(x[off .. off + 16]);
                s.partialStore_f32s(x[off .. off + 16], s.max_f32s(vx, z));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { if (x[t] < 0.0) { x[t] = 0.0; } }
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let z = F32x8.zero();
            let sp = SimdSliceSplit.compute(n, 8);
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                let vx = s.partialLoad_f32s(x[off .. off + 8]);
                s.partialStore_f32s(x[off .. off + 8], s.max_f32s(vx, z));
            }
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { if (x[t] < 0.0) { x[t] = 0.0; } }
        },
        else => {
            let i: usize = 0;
            while (i < n) : (i += 1) { if (x[i] < 0.0) { x[i] = 0.0; } }
        },
    }
}

pub fn normL1F32(arch: Arch, a: []const f32): f32 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = F32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                acc = s.add_f32s(acc, s.abs_f32s(s.partialLoad_f32s(a[off .. off + 16])));
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += @abs(a[t]); }
            return total;
        },
        .X86V3 => {
            let s = X86V3Float.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = F32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.add_f32s(acc, s.abs_f32s(s.partialLoad_f32s(a[off .. off + 8])));
            }
            let total: f32 = s.reduceSum_f32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total += @abs(a[t]); }
            return total;
        },
        else => {
            let total: f32 = 0.0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total += @abs(a[i]); }
            return total;
        },
    }
}

pub fn sumI32(arch: Arch, a: []const i32): i32 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Int.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = I32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                acc = s.wrappingAdd_i32s(acc, s.partialLoad_i32s(a[off .. off + 16]));
            }
            let total: i32 = s.reduceSum_i32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = total +% a[t]; }
            return total;
        },
        .X86V3 => {
            let s = X86V3Int.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = I32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.wrappingAdd_i32s(acc, s.partialLoad_i32s(a[off .. off + 8]));
            }
            let total: i32 = s.reduceSum_i32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = total +% a[t]; }
            return total;
        },
        else => {
            let total: i32 = 0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total = total +% a[i]; }
            return total;
        },
    }
}

pub fn sumU32(arch: Arch, a: []const u32): u32 {
    let n: usize = a.len;
    match (arch.kind) {
        .X86V4 => {
            let s = X86V4Int.tryNew();
            let sp = SimdSliceSplit.compute(n, 16);
            let acc = U32x16.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 16;
                acc = s.wrappingAdd_u32s(acc, s.partialLoad_u32s(a[off .. off + 16]));
            }
            let total: u32 = s.reduceSum_u32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = total +% a[t]; }
            return total;
        },
        .X86V3 => {
            let s = X86V3Int.tryNew();
            let sp = SimdSliceSplit.compute(n, 8);
            let acc = U32x8.zero();
            let k: usize = 0;
            while (k < sp.vector_count) : (k += 1) {
                let off: usize = k * 8;
                acc = s.wrappingAdd_u32s(acc, s.partialLoad_u32s(a[off .. off + 8]));
            }
            let total: u32 = s.reduceSum_u32s(acc);
            let t: usize = sp.tail_offset;
            while (t < n) : (t += 1) { total = total +% a[t]; }
            return total;
        },
        else => {
            let total: u32 = 0;
            let i: usize = 0;
            while (i < n) : (i += 1) { total = total +% a[i]; }
            return total;
        },
    }
}
