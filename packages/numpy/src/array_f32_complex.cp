// packages/numpy/src/array_f32_complex.cp — Float32 & Complex128 N-Dimensional Arrays, Activations & DFT

const std = @import("std");
import { NpyComplex128, PyArrayFlags } from "./npyffi.cp";
import { DType } from "./dtype.cp";
import { NumpyErr } from "./error.cp";
import { Shape, resolveReshape } from "./shape_strides.cp";
import { NdArrayF64 } from "./array_f64.cp";

pub struct NdArrayF32 {
    pub data: []f32;
    pub allocator: std.mem.Allocator;
    pub shape: Shape;
    pub flags: PyArrayFlags;

    pub static fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayF32 {
        return NdArrayF32.full(allocator, shape, 0.0);
    }

    pub static fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayF32 {
        return NdArrayF32.full(allocator, shape, 1.0);
    }

    pub static fn full(allocator: std.mem.Allocator, shape: Shape, val: f32): !NdArrayF32 {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(f32, n) };
        let i: usize = 0;
        while (i < n) { buf[i] = val; i = i + 1; }
        return NdArrayF32 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, vals: []const f32, shape: Shape): !NdArrayF32 {
        if (vals.len != shape.size()) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(f32, vals.len) };
        @memcpy(buf, vals);
        return NdArrayF32 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub static fn fromF64(allocator: std.mem.Allocator, src: NdArrayF64): !NdArrayF32 {
        let buf = try unsafe { allocator.alloc(f32, src.data.len) };
        let i: usize = 0;
        while (i < src.data.len) {
            buf[i] = @floatCast(src.data[i]);
            i = i + 1;
        }
        return NdArrayF32 {
            data: buf,
            allocator: allocator,
            shape: src.shape,
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub fn toF64(allocator: std.mem.Allocator): !NdArrayF64 {
        let buf = try unsafe { allocator.alloc(f64, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) {
            buf[i] = @floatCast(_.data[i]);
            i = i + 1;
        }
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: _.shape,
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) { unsafe { _.allocator.free(_.data); } }
        _.data = &.{};
    }

    pub fn clone(allocator: std.mem.Allocator): !NdArrayF32 {
        return NdArrayF32.fromSlice(allocator, _.data, _.shape);
    }

    pub fn ndim(): usize { return _.shape.ndim; }
    pub fn size(): usize { return _.data.len; }
    pub fn dtype(): DType { return DType.float32(); }
    pub fn nbytes(): usize { return _.data.len * 4; }

    pub fn get1D(i: usize): !f32 {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) { return NumpyErr.IndexOutOfBounds; }
        return _.data[i];
    }

    pub fn set1D(*_, i: usize, v: f32): !void {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) { return NumpyErr.IndexOutOfBounds; }
        _.data[i] = v;
    }

    pub fn get2D(r: usize, c: usize): !f32 {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) { return NumpyErr.IndexOutOfBounds; }
        return _.data[r * _.shape.dims[1] + c];
    }

    pub fn set2D(*_, r: usize, c: usize, v: f32): !void {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) { return NumpyErr.IndexOutOfBounds; }
        _.data[r * _.shape.dims[1] + c] = v;
    }

    pub fn reshape(*_, new_dims: []const isize): !void {
        _.shape = try resolveReshape(_.size(), new_dims);
    }

    pub fn add(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayF32.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] + other.data[i]; i = i + 1; }
        return out;
    }

    pub fn sub(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayF32.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] - other.data[i]; i = i + 1; }
        return out;
    }

    pub fn mul(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayF32.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] * other.data[i]; i = i + 1; }
        return out;
    }

    pub fn scale(allocator: std.mem.Allocator, s: f32): !NdArrayF32 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = out.data[i] * s; i = i + 1; }
        return out;
    }

    pub fn relu(allocator: std.mem.Allocator): !NdArrayF32 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) {
            if (out.data[i] < 0.0) { out.data[i] = 0.0; }
            i = i + 1;
        }
        return out;
    }

    pub fn sigmoid(allocator: std.mem.Allocator): !NdArrayF32 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) {
            out.data[i] = 1.0 / (1.0 + @exp(-out.data[i]));
            i = i + 1;
        }
        return out;
    }

    pub fn softmax1D(allocator: std.mem.Allocator): !NdArrayF32 {
        if (_.data.len == 0) { return NdArrayF32.zeros(allocator, _.shape); }
        let mx = _.data[0];
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] > mx) { mx = _.data[i]; }
            i = i + 1;
        }
        let out = try NdArrayF32.zeros(allocator, _.shape);
        let sum_exp: f32 = 0.0;
        i = 0;
        while (i < _.data.len) {
            const e = @exp(_.data[i] - mx);
            out.data[i] = e;
            sum_exp = sum_exp + e;
            i = i + 1;
        }
        i = 0;
        while (i < out.data.len) {
            out.data[i] = out.data[i] / sum_exp;
            i = i + 1;
        }
        return out;
    }

    pub fn dot1D(other: NdArrayF32): !f32 {
        if (_.shape.ndim != 1 || other.shape.ndim != 1 || _.data.len != other.data.len) {
            return NumpyErr.ShapeMismatch;
        }
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc + _.data[i] * other.data[i]; i = i + 1; }
        return acc;
    }

    pub fn matmul2D(allocator: std.mem.Allocator, other: NdArrayF32): !NdArrayF32 {
        if (_.shape.ndim != 2 || other.shape.ndim != 2 || _.shape.dims[1] != other.shape.dims[0]) {
            return NumpyErr.ShapeMismatch;
        }
        const m = _.shape.dims[0];
        const k = _.shape.dims[1];
        const n = other.shape.dims[1];
        let out = try NdArrayF32.zeros(allocator, Shape.d2(m, n));
        let i: usize = 0;
        while (i < m) {
            let p: usize = 0;
            while (p < k) {
                const aip = _.data[i * k + p];
                let j: usize = 0;
                while (j < n) {
                    out.data[i * n + j] = out.data[i * n + j] + aip * other.data[p * n + j];
                    j = j + 1;
                }
                p = p + 1;
            }
            i = i + 1;
        }
        return out;
    }

    pub fn sum(): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc + _.data[i]; i = i + 1; }
        return acc;
    }

    pub fn mean(): f32 {
        if (_.data.len == 0) { return 0.0; }
        return _.sum() / @as(f32, @floatFromInt(_.data.len));
    }

    pub fn normL2(): f32 {
        let acc: f32 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc + _.data[i] * _.data[i]; i = i + 1; }
        return @sqrt(acc);
    }

    pub fn argmax(): !usize {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let best: usize = 0;
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] > _.data[best]) { best = i; }
            i = i + 1;
        }
        return best;
    }
}

pub struct NdArrayComplex128 {
    pub data: []NpyComplex128;
    pub allocator: std.mem.Allocator;
    pub shape: Shape;

    pub static fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayComplex128 {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(NpyComplex128, n) };
        let i: usize = 0;
        while (i < n) { buf[i] = NpyComplex128.zero(); i = i + 1; }
        return NdArrayComplex128 { data: buf, allocator: allocator, shape: shape };
    }

    pub static fn fromRealImag(allocator: std.mem.Allocator, re: []const f64, im: []const f64, shape: Shape): !NdArrayComplex128 {
        if (re.len != shape.size() || im.len != shape.size()) {
            return NumpyErr.ShapeMismatch;
        }
        let buf = try unsafe { allocator.alloc(NpyComplex128, re.len) };
        let i: usize = 0;
        while (i < re.len) {
            buf[i] = NpyComplex128.init(re[i], im[i]);
            i = i + 1;
        }
        return NdArrayComplex128 { data: buf, allocator: allocator, shape: shape };
    }

    pub static fn fromReal(allocator: std.mem.Allocator, re: []const f64, shape: Shape): !NdArrayComplex128 {
        if (re.len != shape.size()) {
            return NumpyErr.ShapeMismatch;
        }
        let buf = try unsafe { allocator.alloc(NpyComplex128, re.len) };
        let i: usize = 0;
        while (i < re.len) {
            buf[i] = NpyComplex128.init(re[i], 0.0);
            i = i + 1;
        }
        return NdArrayComplex128 { data: buf, allocator: allocator, shape: shape };
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) { unsafe { _.allocator.free(_.data); } }
        _.data = &.{};
    }

    pub fn size(): usize { return _.data.len; }
    pub fn dtype(): DType { return DType.complex128(); }

    pub fn realPart(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].real; i = i + 1; }
        return out;
    }

    pub fn imagPart(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].imag; i = i + 1; }
        return out;
    }

    pub fn magnitude(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].abs(); i = i + 1; }
        return out;
    }

    pub fn conj(allocator: std.mem.Allocator): !NdArrayComplex128 {
        let out = try NdArrayComplex128.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].conj(); i = i + 1; }
        return out;
    }

    pub fn add(allocator: std.mem.Allocator, other: NdArrayComplex128): !NdArrayComplex128 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayComplex128.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].add(other.data[i]); i = i + 1; }
        return out;
    }

    pub fn mul(allocator: std.mem.Allocator, other: NdArrayComplex128): !NdArrayComplex128 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayComplex128.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i].mul(other.data[i]); i = i + 1; }
        return out;
    }

    pub fn vdot(other: NdArrayComplex128): !NpyComplex128 {
        if (_.data.len != other.data.len) { return NumpyErr.ShapeMismatch; }
        let acc = NpyComplex128.zero();
        let i: usize = 0;
        while (i < _.data.len) {
            acc = acc.add(_.data[i].conj().mul(other.data[i]));
            i = i + 1;
        }
        return acc;
    }

    pub fn dft1D(allocator: std.mem.Allocator): !NdArrayComplex128 {
        if (_.shape.ndim != 1) { return NumpyErr.DimensionMismatch; }
        const n = _.data.len;
        let out = try NdArrayComplex128.zeros(allocator, Shape.d1(n));
        if (n == 0) { return out; }
        const nf: f64 = @floatFromInt(n);
        let k: usize = 0;
        while (k < n) {
            let acc = NpyComplex128.zero();
            let t: usize = 0;
            while (t < n) {
                const angle = -2.0 * std.math.pi * @as(f64, @floatFromInt(k * t)) / nf;
                const w = NpyComplex128.init(@cos(angle), @sin(angle));
                acc = acc.add(_.data[t].mul(w));
                t = t + 1;
            }
            out.data[k] = acc;
            k = k + 1;
        }
        return out;
    }

    pub fn idft1D(allocator: std.mem.Allocator): !NdArrayComplex128 {
        if (_.shape.ndim != 1) { return NumpyErr.DimensionMismatch; }
        const n = _.data.len;
        let out = try NdArrayComplex128.zeros(allocator, Shape.d1(n));
        if (n == 0) { return out; }
        const nf: f64 = @floatFromInt(n);
        const inv_n = 1.0 / nf;
        let t: usize = 0;
        while (t < n) {
            let acc = NpyComplex128.zero();
            let k: usize = 0;
            while (k < n) {
                const angle = 2.0 * std.math.pi * @as(f64, @floatFromInt(k * t)) / nf;
                const w = NpyComplex128.init(@cos(angle), @sin(angle));
                acc = acc.add(_.data[k].mul(w));
                k = k + 1;
            }
            out.data[t] = NpyComplex128.init(acc.real * inv_n, acc.imag * inv_n);
            t = t + 1;
        }
        return out;
    }
}
