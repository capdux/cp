// packages/numpy/src/array_i64.cp — Int64 & Bool N-Dimensional Arrays, Masks, Comparisons & Histograms

const std = @import("std");
import { NpySearchSide, PyArrayFlags } from "./npyffi.cp";
import { DType } from "./dtype.cp";
import { NumpyErr } from "./error.cp";
import { Shape, NdIndexIter, resolveReshape } from "./shape_strides.cp";

pub struct NdArrayBool {
    pub data: []bool;
    pub allocator: std.mem.Allocator;
    pub shape: Shape;

    pub static fn full(allocator: std.mem.Allocator, shape: Shape, val: bool): !NdArrayBool {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(bool, n) };
        let i: usize = 0;
        while (i < n) { buf[i] = val; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: shape };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, vals: []const bool, shape: Shape): !NdArrayBool {
        if (vals.len != shape.size()) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(bool, vals.len) };
        @memcpy(buf, vals);
        return NdArrayBool { data: buf, allocator: allocator, shape: shape };
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) { unsafe { _.allocator.free(_.data); } }
        _.data = &.{};
    }

    pub fn any(): bool {
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i]) { return true; }
            i = i + 1;
        }
        return false;
    }

    pub fn all(): bool {
        let i: usize = 0;
        while (i < _.data.len) {
            if (!_.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    pub fn countTrue(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i]) { cnt = cnt + 1; }
            i = i + 1;
        }
        return cnt;
    }

    pub fn logicalNot(allocator: std.mem.Allocator): !NdArrayBool {
        let buf = try unsafe { allocator.alloc(bool, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { buf[i] = !_.data[i]; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: _.shape };
    }

    pub fn logicalAnd(allocator: std.mem.Allocator, other: NdArrayBool): !NdArrayBool {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(bool, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { buf[i] = _.data[i] && other.data[i]; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: _.shape };
    }

    pub fn logicalOr(allocator: std.mem.Allocator, other: NdArrayBool): !NdArrayBool {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(bool, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { buf[i] = _.data[i] || other.data[i]; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: _.shape };
    }

    pub fn nonzeroFlat(allocator: std.mem.Allocator): ![]usize {
        const cnt = _.countTrue();
        let out = try unsafe { allocator.alloc(usize, cnt) };
        let w: usize = 0;
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i]) {
                out[w] = i;
                w = w + 1;
            }
            i = i + 1;
        }
        return out;
    }
}

pub struct NdArrayI64 {
    pub data: []i64;
    pub allocator: std.mem.Allocator;
    pub shape: Shape;
    pub flags: PyArrayFlags;

    pub static fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayI64 {
        return NdArrayI64.full(allocator, shape, 0);
    }

    pub static fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayI64 {
        return NdArrayI64.full(allocator, shape, 1);
    }

    pub static fn full(allocator: std.mem.Allocator, shape: Shape, val: i64): !NdArrayI64 {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(i64, n) };
        let i: usize = 0;
        while (i < n) { buf[i] = val; i = i + 1; }
        return NdArrayI64 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, vals: []const i64, shape: Shape): !NdArrayI64 {
        if (vals.len != shape.size()) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(i64, vals.len) };
        @memcpy(buf, vals);
        return NdArrayI64 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub static fn arange(allocator: std.mem.Allocator, start: i64, stop: i64, step: i64): !NdArrayI64 {
        if (step == 0) { return NumpyErr.InvalidValue; }
        let cnt: usize = 0;
        if (step > 0 && stop > start) {
            cnt = @intCast(@divTrunc(stop - start + step - 1, step));
        } else if (step < 0 && stop < start) {
            const ns = -step;
            cnt = @intCast(@divTrunc(start - stop + ns - 1, ns));
        }
        let buf = try unsafe { allocator.alloc(i64, cnt) };
        let i: usize = 0;
        while (i < cnt) {
            buf[i] = start + @as(i64, @intCast(i)) * step;
            i = i + 1;
        }
        return NdArrayI64 {
            data: buf,
            allocator: allocator,
            shape: Shape.d1(cnt),
            flags: PyArrayFlags.defaultC(),
        };
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) { unsafe { _.allocator.free(_.data); } }
        _.data = &.{};
    }

    pub fn clone(allocator: std.mem.Allocator): !NdArrayI64 {
        return NdArrayI64.fromSlice(allocator, _.data, _.shape);
    }

    pub fn ndim(): usize { return _.shape.ndim; }
    pub fn size(): usize { return _.data.len; }
    pub fn dtype(): DType { return DType.int64(); }

    pub fn get1D(i: usize): !i64 {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) { return NumpyErr.IndexOutOfBounds; }
        return _.data[i];
    }

    pub fn set1D(*_, i: usize, v: i64): !void {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) { return NumpyErr.IndexOutOfBounds; }
        _.data[i] = v;
    }

    pub fn get2D(r: usize, c: usize): !i64 {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) { return NumpyErr.IndexOutOfBounds; }
        return _.data[r * _.shape.dims[1] + c];
    }

    pub fn set2D(*_, r: usize, c: usize, v: i64): !void {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) { return NumpyErr.IndexOutOfBounds; }
        _.data[r * _.shape.dims[1] + c] = v;
    }

    pub fn reshape(*_, new_dims: []const isize): !void {
        _.shape = try resolveReshape(_.size(), new_dims);
    }

    pub fn transpose2D(allocator: std.mem.Allocator): !NdArrayI64 {
        if (_.shape.ndim != 2) { return NumpyErr.DimensionMismatch; }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayI64.zeros(allocator, Shape.d2(cols, rows));
        let r: usize = 0;
        while (r < rows) {
            let c: usize = 0;
            while (c < cols) {
                out.data[c * rows + r] = _.data[r * cols + c];
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }

    pub fn add(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayI64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] + other.data[i]; i = i + 1; }
        return out;
    }

    pub fn sub(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayI64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] - other.data[i]; i = i + 1; }
        return out;
    }

    pub fn mul(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayI64 {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let out = try NdArrayI64.zeros(allocator, _.shape);
        let i: usize = 0;
        while (i < _.data.len) { out.data[i] = _.data[i] * other.data[i]; i = i + 1; }
        return out;
    }

    pub fn sum(): i64 {
        let acc: i64 = 0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc + _.data[i]; i = i + 1; }
        return acc;
    }

    pub fn min(): !i64 {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] < m) { m = _.data[i]; }
            i = i + 1;
        }
        return m;
    }

    pub fn max(): !i64 {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] > m) { m = _.data[i]; }
            i = i + 1;
        }
        return m;
    }

    pub fn sorted(allocator: std.mem.Allocator): !NdArrayI64 {
        let out = try _.clone(allocator);
        let i: usize = 1;
        while (i < out.data.len) {
            const key = out.data[i];
            let j: usize = i;
            while (j > 0 && out.data[j - 1] > key) {
                out.data[j] = out.data[j - 1];
                j = j - 1;
            }
            out.data[j] = key;
            i = i + 1;
        }
        return out;
    }

    pub fn searchsorted(val: i64, side: NpySearchSide): usize {
        let lo: usize = 0;
        let hi: usize = _.data.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cond = if (side == NpySearchSide.Left) _.data[mid] < val else _.data[mid] <= val;
            if (cond) { lo = mid + 1; } else { hi = mid; }
        }
        return lo;
    }

    pub fn bincount(allocator: std.mem.Allocator, minlength: usize): !NdArrayI64 {
        let mx: usize = minlength;
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i] < 0) { return NumpyErr.InvalidValue; }
            const v: usize = @intCast(_.data[i]);
            if (v + 1 > mx) { mx = v + 1; }
            i = i + 1;
        }
        let out = try NdArrayI64.zeros(allocator, Shape.d1(mx));
        i = 0;
        while (i < _.data.len) {
            const v: usize = @intCast(_.data[i]);
            out.data[v] = out.data[v] + 1;
            i = i + 1;
        }
        return out;
    }

    pub fn greaterScalar(allocator: std.mem.Allocator, threshold: i64): !NdArrayBool {
        let buf = try unsafe { allocator.alloc(bool, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { buf[i] = _.data[i] > threshold; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: _.shape };
    }

    pub fn equal(allocator: std.mem.Allocator, other: NdArrayI64): !NdArrayBool {
        if (!_.shape.equals(other.shape)) { return NumpyErr.ShapeMismatch; }
        let buf = try unsafe { allocator.alloc(bool, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { buf[i] = _.data[i] == other.data[i]; i = i + 1; }
        return NdArrayBool { data: buf, allocator: allocator, shape: _.shape };
    }

    pub fn equals(other: NdArrayI64): bool {
        if (!_.shape.equals(other.shape)) { return false; }
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i] != other.data[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}
