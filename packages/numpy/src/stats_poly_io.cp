// packages/numpy/src/stats_poly_io.cp — Statistics, Polynomials, Interpolation & .npy Binary Format Serialization

const std = @import("std");
import { NumpyErr } from "./error.cp";
import { Shape, MAX_NDIM } from "./shape_strides.cp";
import { NdArrayF64 } from "./array_f64.cp";
import { NdArrayI64 } from "./array_i64.cp";

pub const NPY_MAGIC: []const u8 = "\x93NUMPY";

pub struct HistogramResult {
    pub counts: NdArrayI64;
    pub bin_edges: NdArrayF64;

    pub fn deinit(*_) {
        _.counts.deinit();
        _.bin_edges.deinit();
    }
}

pub fn histogram1D(allocator: std.mem.Allocator, a: NdArrayF64, bins: usize): !HistogramResult {
    if (bins == 0 || a.data.len == 0) {
        return NumpyErr.InvalidValue;
    }
    const lo = try a.min();
    const hi = try a.max();
    const range_lo = if (lo == hi) lo - 0.5 else lo;
    const range_hi = if (lo == hi) hi + 0.5 else hi;
    let edges = try NdArrayF64.linspace(allocator, range_lo, range_hi, bins + 1, true);
    let counts = try NdArrayI64.zeros(allocator, Shape.d1(bins));
    const width = (range_hi - range_lo) / @as(f64, @floatFromInt(bins));
    let i: usize = 0;
    while (i < a.data.len) {
        const v = a.data[i];
        let b_idx: usize = 0;
        if (v >= range_hi) {
            b_idx = bins - 1;
        } else if (v > range_lo) {
            const raw: usize = @intFromFloat(@floor((v - range_lo) / width));
            b_idx = if (raw >= bins) bins - 1 else raw;
        }
        counts.data[b_idx] = counts.data[b_idx] + 1;
        i = i + 1;
    }
    return HistogramResult { counts: counts, bin_edges: edges };
}

pub fn covariance1D(a: NdArrayF64, b: NdArrayF64, ddof: usize): !f64 {
    if (a.data.len != b.data.len || a.data.len <= ddof) {
        return NumpyErr.ShapeMismatch;
    }
    const ma = a.mean();
    const mb = b.mean();
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < a.data.len) {
        acc = acc + (a.data[i] - ma) * (b.data[i] - mb);
        i = i + 1;
    }
    return acc / @as(f64, @floatFromInt(a.data.len - ddof));
}

pub fn corrcoef1D(a: NdArrayF64, b: NdArrayF64): !f64 {
    const cov = try covariance1D(a, b, 1);
    const sa = a.stdDev(1);
    const sb = b.stdDev(1);
    if (sa == 0.0 || sb == 0.0) {
        return 0.0;
    }
    return cov / (sa * sb);
}

pub fn zscore1D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64 {
    const m = a.mean();
    const s = a.stdDev(0);
    let out = try NdArrayF64.zeros(allocator, a.shape);
    if (s == 0.0) { return out; }
    let i: usize = 0;
    while (i < a.data.len) {
        out.data[i] = (a.data[i] - m) / s;
        i = i + 1;
    }
    return out;
}

pub fn minMaxNormalize1D(allocator: std.mem.Allocator, a: NdArrayF64): !NdArrayF64 {
    if (a.data.len == 0) { return NdArrayF64.zeros(allocator, a.shape); }
    const lo = try a.min();
    const hi = try a.max();
    const span = hi - lo;
    let out = try NdArrayF64.zeros(allocator, a.shape);
    if (span == 0.0) { return out; }
    let i: usize = 0;
    while (i < a.data.len) {
        out.data[i] = (a.data[i] - lo) / span;
        i = i + 1;
    }
    return out;
}

pub fn movingAverage1D(allocator: std.mem.Allocator, a: NdArrayF64, window: usize): !NdArrayF64 {
    if (window == 0 || window > a.data.len) {
        return NumpyErr.InvalidValue;
    }
    const out_len = a.data.len - window + 1;
    let out = try NdArrayF64.zeros(allocator, Shape.d1(out_len));
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < window) {
        acc = acc + a.data[i];
        i = i + 1;
    }
    const inv_w = 1.0 / @as(f64, @floatFromInt(window));
    out.data[0] = acc * inv_w;
    let j: usize = 1;
    while (j < out_len) {
        acc = acc - a.data[j - 1] + a.data[j + window - 1];
        out.data[j] = acc * inv_w;
        j = j + 1;
    }
    return out;
}

// Polynomial operations (highest degree first, matching numpy.poly1d)
pub fn polyval(coeffs: []const f64, x: f64): f64 {
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i < coeffs.len) {
        acc = acc * x + coeffs[i];
        i = i + 1;
    }
    return acc;
}

pub fn polyder(allocator: std.mem.Allocator, coeffs: []const f64): !NdArrayF64 {
    if (coeffs.len <= 1) {
        return NdArrayF64.zeros(allocator, Shape.d1(1));
    }
    const deg = coeffs.len - 1;
    let out = try NdArrayF64.zeros(allocator, Shape.d1(deg));
    let i: usize = 0;
    while (i < deg) {
        const power: f64 = @floatFromInt(deg - i);
        out.data[i] = coeffs[i] * power;
        i = i + 1;
    }
    return out;
}

pub fn polyint(allocator: std.mem.Allocator, coeffs: []const f64, constant: f64): !NdArrayF64 {
    let out = try NdArrayF64.zeros(allocator, Shape.d1(coeffs.len + 1));
    let i: usize = 0;
    while (i < coeffs.len) {
        const power: f64 = @floatFromInt(coeffs.len - i);
        out.data[i] = coeffs[i] / power;
        i = i + 1;
    }
    out.data[coeffs.len] = constant;
    return out;
}

pub fn polymul(allocator: std.mem.Allocator, a: []const f64, b: []const f64): !NdArrayF64 {
    if (a.len == 0 || b.len == 0) {
        return NdArrayF64.zeros(allocator, Shape.d1(0));
    }
    const n = a.len + b.len - 1;
    let out = try NdArrayF64.zeros(allocator, Shape.d1(n));
    let i: usize = 0;
    while (i < a.len) {
        let j: usize = 0;
        while (j < b.len) {
            out.data[i + j] = out.data[i + j] + a[i] * b[j];
            j = j + 1;
        }
        i = i + 1;
    }
    return out;
}

pub struct LinearFit {
    pub slope: f64;
    pub intercept: f64;
    pub r_squared: f64;

    pub fn predict(x: f64): f64 {
        return _.slope * x + _.intercept;
    }
}

pub fn polyfitLinear(x: NdArrayF64, y: NdArrayF64): !LinearFit {
    if (x.data.len != y.data.len || x.data.len < 2) {
        return NumpyErr.ShapeMismatch;
    }
    const mx = x.mean();
    const my = y.mean();
    let sxx: f64 = 0.0;
    let sxy: f64 = 0.0;
    let syy: f64 = 0.0;
    let i: usize = 0;
    while (i < x.data.len) {
        const dx = x.data[i] - mx;
        const dy = y.data[i] - my;
        sxx = sxx + dx * dx;
        sxy = sxy + dx * dy;
        syy = syy + dy * dy;
        i = i + 1;
    }
    if (sxx == 0.0) {
        return NumpyErr.SingularMatrix;
    }
    const slope = sxy / sxx;
    const intercept = my - slope * mx;
    const r2: f64 = if (syy == 0.0) 1.0 else (sxy * sxy) / (sxx * syy);
    return LinearFit { slope: slope, intercept: intercept, r_squared: r2 };
}

pub fn trapz1D(y: NdArrayF64, dx: f64): f64 {
    if (y.data.len <= 1) { return 0.0; }
    let acc: f64 = 0.0;
    let i: usize = 0;
    while (i + 1 < y.data.len) {
        acc = acc + 0.5 * (y.data[i] + y.data[i + 1]) * dx;
        i = i + 1;
    }
    return acc;
}

pub fn interp1D(xp: []const f64, fp: []const f64, x: f64): !f64 {
    if (xp.len != fp.len || xp.len == 0) {
        return NumpyErr.ShapeMismatch;
    }
    if (x <= xp[0]) { return fp[0]; }
    if (x >= xp[xp.len - 1]) { return fp[fp.len - 1]; }
    let i: usize = 0;
    while (i + 1 < xp.len) {
        if (x >= xp[i] && x <= xp[i + 1]) {
            const span = xp[i + 1] - xp[i];
            if (span == 0.0) { return fp[i]; }
            const t = (x - xp[i]) / span;
            return fp[i] + t * (fp[i + 1] - fp[i]);
        }
        i = i + 1;
    }
    return fp[fp.len - 1];
}

// Authentic NumPy .npy v1.0 Binary Format Serialization & Deserialization for float64 arrays
pub fn serializeNpyF64(allocator: std.mem.Allocator, arr: NdArrayF64): ![]u8 {
    let hdr_buf: [256]u8 = std.mem.zeroes([256]u8);
    let shape_buf: [128]u8 = std.mem.zeroes([128]u8);
    let spos: usize = 0;
    shape_buf[spos] = '(';
    spos = spos + 1;
    let i: usize = 0;
    while (i < arr.shape.ndim) {
        const part = std.fmt.bufPrint(shape_buf[spos..], "{d}", .{arr.shape.dims[i]}) catch return NumpyErr.InvalidValue;
        spos = spos + part.len;
        if (arr.shape.ndim == 1 || i + 1 < arr.shape.ndim) {
            shape_buf[spos] = ',';
            spos = spos + 1;
            if (i + 1 < arr.shape.ndim) {
                shape_buf[spos] = ' ';
                spos = spos + 1;
            }
        }
        i = i + 1;
    }
    shape_buf[spos] = ')';
    spos = spos + 1;

    const dict_str = std.fmt.bufPrint(
        hdr_buf[0..],
        "{{'descr': '<f8', 'fortran_order': False, 'shape': {s}, }}",
        .{shape_buf[0..spos]},
    ) catch return NumpyErr.InvalidValue;

    // Pad header so (10 + header_len) is a multiple of 64 bytes
    const raw_total = 10 + dict_str.len + 1;
    const rem = raw_total % 64;
    const pad_len: usize = if (rem == 0) @as(usize, 0) else 64 - rem;
    const hdr_len: usize = dict_str.len + pad_len + 1;
    const data_bytes = arr.data.len * 8;
    const total_bytes = 10 + hdr_len + data_bytes;

    let out = try unsafe { allocator.alloc(u8, total_bytes) };
    @memcpy(out[0..6], NPY_MAGIC);
    out[6] = 1;
    out[7] = 0;
    std.mem.writeInt(u16, out[8..10], @intCast(hdr_len), .little);
    @memcpy(out[10..(10 + dict_str.len)], dict_str);
    let p: usize = 0;
    while (p < pad_len) {
        out[10 + dict_str.len + p] = ' ';
        p = p + 1;
    }
    out[10 + dict_str.len + pad_len] = '\n';

    let off = 10 + hdr_len;
    let k: usize = 0;
    while (k < arr.data.len) {
        const bits: u64 = @bitCast(arr.data[k]);
        std.mem.writeInt(u64, out[off..][0..8], bits, .little);
        off = off + 8;
        k = k + 1;
    }
    return out;
}

pub fn deserializeNpyF64(allocator: std.mem.Allocator, bytes: []const u8): !NdArrayF64 {
    if (bytes.len < 10) { return NumpyErr.InvalidValue; }
    if (!std.mem.eql(u8, bytes[0..6], NPY_MAGIC)) {
        return NumpyErr.InvalidValue;
    }
    const major = bytes[6];
    let hdr_len: usize = 0;
    let hdr_start: usize = 10;
    if (major == 1) {
        hdr_len = @as(usize, std.mem.readInt(u16, bytes[8..10], .little));
    } else if (major == 2) {
        if (bytes.len < 12) { return NumpyErr.InvalidValue; }
        hdr_len = @as(usize, std.mem.readInt(u32, bytes[8..12], .little));
        hdr_start = 12;
    } else {
        return NumpyErr.InvalidValue;
    }
    if (hdr_start + hdr_len > bytes.len) {
        return NumpyErr.InvalidValue;
    }
    const hdr_str = bytes[hdr_start..(hdr_start + hdr_len)];
    if (std.mem.indexOf(u8, hdr_str, "<f8") == null) {
        return NumpyErr.DTypeMismatch;
    }
    const shape_key = std.mem.indexOf(u8, hdr_str, "'shape'") orelse return NumpyErr.InvalidValue;
    const lp_rel = std.mem.indexOfScalar(u8, hdr_str[shape_key..], '(') orelse return NumpyErr.InvalidValue;
    const lp = shape_key + lp_rel;
    const rp_rel = std.mem.indexOfScalar(u8, hdr_str[lp..], ')') orelse return NumpyErr.InvalidValue;
    const inside = hdr_str[(lp + 1)..(lp + rp_rel)];

    let shape = Shape.scalar();
    let pos: usize = 0;
    while (pos < inside.len) {
        while (pos < inside.len && (inside[pos] == ' ' || inside[pos] == ',')) {
            pos = pos + 1;
        }
        if (pos >= inside.len) { break; }
        const start = pos;
        while (pos < inside.len && inside[pos] >= '0' && inside[pos] <= '9') {
            pos = pos + 1;
        }
        if (pos > start) {
            if (shape.ndim >= MAX_NDIM) { return NumpyErr.DimensionMismatch; }
            const d = std.fmt.parseInt(usize, inside[start..pos], 10) catch return NumpyErr.InvalidValue;
            shape.dims[shape.ndim] = d;
            shape.ndim = shape.ndim + 1;
        }
    }

    const payload = bytes[(hdr_start + hdr_len)..];
    const count = shape.size();
    if (payload.len < count * 8) {
        return NumpyErr.ShapeMismatch;
    }
    let out = try NdArrayF64.zeros(allocator, shape);
    let k: usize = 0;
    while (k < count) {
        const off = k * 8;
        const bits = std.mem.readInt(u64, payload[off..][0..8], .little);
        out.data[k] = @bitCast(bits);
        k = k + 1;
    }
    return out;
}
