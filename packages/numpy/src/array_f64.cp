// packages/numpy/src/array_f64.cp — Float64 N-Dimensional Array (array.rs + convert.rs + array_like.rs)

const std = @import("std");
import { NpyOrder, NpySearchSide, PyArrayFlags, NPY_ARRAY_WRITEABLE } from "./npyffi.cp";
import { DType } from "./dtype.cp";
import { NumpyErr } from "./error.cp";
import { BorrowKey } from "./borrow.cp";
import { Shape, Strides, SliceSpec, NdIndexIter, MAX_NDIM, resolveReshape } from "./shape_strides.cp";

pub struct NdArrayF64 {
    pub data: []f64;
    pub allocator: std.mem.Allocator;
    pub shape: Shape;
    pub flags: PyArrayFlags;
    pub owns_data: bool;

    pub static fn zeros(allocator: std.mem.Allocator, shape: Shape): !NdArrayF64 {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(f64, n) };
        let i: usize = 0;
        while (i < n) {
            buf[i] = 0.0;
            i = i + 1;
        }
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub static fn ones(allocator: std.mem.Allocator, shape: Shape): !NdArrayF64 {
        return NdArrayF64.full(allocator, shape, 1.0);
    }

    pub static fn full(allocator: std.mem.Allocator, shape: Shape, fill_val: f64): !NdArrayF64 {
        const n = shape.size();
        let buf = try unsafe { allocator.alloc(f64, n) };
        let i: usize = 0;
        while (i < n) {
            buf[i] = fill_val;
            i = i + 1;
        }
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, vals: []const f64, shape: Shape): !NdArrayF64 {
        if (vals.len != shape.size()) {
            return NumpyErr.ShapeMismatch;
        }
        let buf = try unsafe { allocator.alloc(f64, vals.len) };
        @memcpy(buf, vals);
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: shape,
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub static fn fromSlice1D(allocator: std.mem.Allocator, vals: []const f64): !NdArrayF64 {
        return NdArrayF64.fromSlice(allocator, vals, Shape.d1(vals.len));
    }

    pub static fn arange(allocator: std.mem.Allocator, start: f64, stop: f64, step: f64): !NdArrayF64 {
        if (step == 0.0) {
            return NumpyErr.InvalidValue;
        }
        let cnt: usize = 0;
        if (step > 0.0 && stop > start) {
            const diff = (stop - start) / step;
            cnt = @intFromFloat(@ceil(diff));
        } else if (step < 0.0 && stop < start) {
            const diff = (start - stop) / (-step);
            cnt = @intFromFloat(@ceil(diff));
        }
        let buf = try unsafe { allocator.alloc(f64, cnt) };
        let i: usize = 0;
        while (i < cnt) {
            buf[i] = start + @as(f64, @floatFromInt(i)) * step;
            i = i + 1;
        }
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: Shape.d1(cnt),
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub static fn linspace(allocator: std.mem.Allocator, start: f64, stop: f64, num: usize, endpoint: bool): !NdArrayF64 {
        let buf = try unsafe { allocator.alloc(f64, num) };
        if (num == 0) {
            return NdArrayF64 {
                data: buf,
                allocator: allocator,
                shape: Shape.d1(0),
                flags: PyArrayFlags.defaultC(),
                owns_data: true,
            };
        }
        if (num == 1) {
            buf[0] = start;
            return NdArrayF64 {
                data: buf,
                allocator: allocator,
                shape: Shape.d1(1),
                flags: PyArrayFlags.defaultC(),
                owns_data: true,
            };
        }
        const denom: f64 = if (endpoint) @floatFromInt(num - 1) else @floatFromInt(num);
        const step = (stop - start) / denom;
        let i: usize = 0;
        while (i < num) {
            if (endpoint && i == num - 1) {
                buf[i] = stop;
            } else {
                buf[i] = start + @as(f64, @floatFromInt(i)) * step;
            }
            i = i + 1;
        }
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: Shape.d1(num),
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub static fn logspace(allocator: std.mem.Allocator, start: f64, stop: f64, num: usize, base: f64): !NdArrayF64 {
        let lin = try NdArrayF64.linspace(allocator, start, stop, num, true);
        let i: usize = 0;
        while (i < lin.data.len) {
            lin.data[i] = std.math.pow(f64, base, lin.data[i]);
            i = i + 1;
        }
        return lin;
    }

    pub static fn eye(allocator: std.mem.Allocator, rows: usize, cols: usize, k: isize): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, Shape.d2(rows, cols));
        let r: usize = 0;
        while (r < rows) {
            const c_signed: isize = @as(isize, @intCast(r)) + k;
            if (c_signed >= 0 && c_signed < @as(isize, @intCast(cols))) {
                const c: usize = @intCast(c_signed);
                out.data[r * cols + c] = 1.0;
            }
            r = r + 1;
        }
        return out;
    }

    pub static fn identity(allocator: std.mem.Allocator, n: usize): !NdArrayF64 {
        return NdArrayF64.eye(allocator, n, n, 0);
    }

    pub static fn diagFrom1D(allocator: std.mem.Allocator, vec: []const f64, k: isize): !NdArrayF64 {
        const abs_k: usize = if (k < 0) @intCast(-k) else @intCast(k);
        const dim = vec.len + abs_k;
        let out = try NdArrayF64.zeros(allocator, Shape.d2(dim, dim));
        let i: usize = 0;
        while (i < vec.len) {
            const r: usize = if (k < 0) i + abs_k else i;
            const c: usize = if (k > 0) i + abs_k else i;
            out.data[r * dim + c] = vec[i];
            i = i + 1;
        }
        return out;
    }

    pub fn deinit(*_) {
        if (_.owns_data && _.data.len > 0) {
            unsafe { _.allocator.free(_.data); }
        }
        _.data = &.{};
        _.owns_data = false;
    }

    pub fn clone(allocator: std.mem.Allocator): !NdArrayF64 {
        return NdArrayF64.fromSlice(allocator, _.data, _.shape);
    }

    pub fn ndim(): usize { return _.shape.ndim; }
    pub fn size(): usize { return _.data.len; }
    pub fn isEmpty(): bool { return _.data.len == 0; }
    pub fn dtype(): DType { return DType.float64(); }
    pub fn nbytes(): usize { return _.data.len * 8; }

    pub fn borrowKey(): BorrowKey {
        const addr: usize = if (_.data.len > 0) unsafe { @intFromPtr(_.data.ptr) } else 0;
        return BorrowKey.init(addr, _.nbytes(), 8, 8, addr);
    }

    pub fn get1D(i: usize): !f64 {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) {
            return NumpyErr.IndexOutOfBounds;
        }
        return _.data[i];
    }

    pub fn set1D(*_, i: usize, v: f64): !void {
        if (_.shape.ndim != 1 || i >= _.shape.dims[0]) {
            return NumpyErr.IndexOutOfBounds;
        }
        _.data[i] = v;
    }

    pub fn get2D(r: usize, c: usize): !f64 {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) {
            return NumpyErr.IndexOutOfBounds;
        }
        return _.data[r * _.shape.dims[1] + c];
    }

    pub fn set2D(*_, r: usize, c: usize, v: f64): !void {
        if (_.shape.ndim != 2 || r >= _.shape.dims[0] || c >= _.shape.dims[1]) {
            return NumpyErr.IndexOutOfBounds;
        }
        _.data[r * _.shape.dims[1] + c] = v;
    }

    pub fn getND(indices: []const usize): !f64 {
        const flat = try _.shape.ravelIndex(indices);
        return _.data[flat];
    }

    pub fn setND(*_, indices: []const usize, v: f64): !void {
        const flat = try _.shape.ravelIndex(indices);
        _.data[flat] = v;
    }

    pub fn reshape(*_, new_dims: []const isize): !void {
        const ns = try resolveReshape(_.size(), new_dims);
        _.shape = ns;
    }

    pub fn reshaped(allocator: std.mem.Allocator, new_dims: []const isize): !NdArrayF64 {
        const ns = try resolveReshape(_.size(), new_dims);
        return NdArrayF64.fromSlice(allocator, _.data, ns);
    }

    pub fn flatten(allocator: std.mem.Allocator): !NdArrayF64 {
        return NdArrayF64.fromSlice(allocator, _.data, Shape.d1(_.data.len));
    }

    pub fn transpose2D(allocator: std.mem.Allocator): !NdArrayF64 {
        if (_.shape.ndim != 2) {
            return NumpyErr.DimensionMismatch;
        }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, Shape.d2(cols, rows));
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

    pub fn slice1D(allocator: std.mem.Allocator, spec: SliceSpec): !NdArrayF64 {
        if (_.shape.ndim != 1) {
            return NumpyErr.DimensionMismatch;
        }
        const res = try spec.resolve(_.shape.dims[0]);
        let out = try NdArrayF64.zeros(allocator, Shape.d1(res.len));
        let i: usize = 0;
        while (i < res.len) {
            out.data[i] = _.data[res.indexAt(i)];
            i = i + 1;
        }
        return out;
    }

    pub fn slice2D(allocator: std.mem.Allocator, row_spec: SliceSpec, col_spec: SliceSpec): !NdArrayF64 {
        if (_.shape.ndim != 2) {
            return NumpyErr.DimensionMismatch;
        }
        const rr = try row_spec.resolve(_.shape.dims[0]);
        const cr = try col_spec.resolve(_.shape.dims[1]);
        const src_cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, Shape.d2(rr.len, cr.len));
        let i: usize = 0;
        while (i < rr.len) {
            const sr = rr.indexAt(i);
            let j: usize = 0;
            while (j < cr.len) {
                const sc = cr.indexAt(j);
                out.data[i * cr.len + j] = _.data[sr * src_cols + sc];
                j = j + 1;
            }
            i = i + 1;
        }
        return out;
    }

    pub fn tril(allocator: std.mem.Allocator, k: isize): !NdArrayF64 {
        if (_.shape.ndim != 2) {
            return NumpyErr.DimensionMismatch;
        }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, _.shape);
        let r: usize = 0;
        while (r < rows) {
            let c: usize = 0;
            while (c < cols) {
                if (@as(isize, @intCast(c)) <= @as(isize, @intCast(r)) + k) {
                    out.data[r * cols + c] = _.data[r * cols + c];
                }
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }

    pub fn triu(allocator: std.mem.Allocator, k: isize): !NdArrayF64 {
        if (_.shape.ndim != 2) {
            return NumpyErr.DimensionMismatch;
        }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, _.shape);
        let r: usize = 0;
        while (r < rows) {
            let c: usize = 0;
            while (c < cols) {
                if (@as(isize, @intCast(c)) >= @as(isize, @intCast(r)) + k) {
                    out.data[r * cols + c] = _.data[r * cols + c];
                }
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }

    pub fn extractDiag(allocator: std.mem.Allocator, k: isize): !NdArrayF64 {
        if (_.shape.ndim != 2) {
            return NumpyErr.DimensionMismatch;
        }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let cnt: usize = 0;
        let r: usize = 0;
        while (r < rows) {
            const cs: isize = @as(isize, @intCast(r)) + k;
            if (cs >= 0 && cs < @as(isize, @intCast(cols))) {
                cnt = cnt + 1;
            }
            r = r + 1;
        }
        let out = try NdArrayF64.zeros(allocator, Shape.d1(cnt));
        let idx: usize = 0;
        r = 0;
        while (r < rows) {
            const cs: isize = @as(isize, @intCast(r)) + k;
            if (cs >= 0 && cs < @as(isize, @intCast(cols))) {
                out.data[idx] = _.data[r * cols + @as(usize, @intCast(cs))];
                idx = idx + 1;
            }
            r = r + 1;
        }
        return out;
    }

    // Elementwise broadcasted binary operations
    pub fn broadcastBinary(allocator: std.mem.Allocator, other: NdArrayF64, op: u8): !NdArrayF64 {
        const out_shape = try _.shape.broadcastWith(other.shape);
        const a_st = try _.shape.cStrides(1).broadcastTo(_.shape, out_shape);
        const b_st = try other.shape.cStrides(1).broadcastTo(other.shape, out_shape);
        let out = try NdArrayF64.zeros(allocator, out_shape);
        let iter = NdIndexIter.init(out_shape);
        let flat: usize = 0;
        while (!iter.done) {
            const idx = iter.current[0..out_shape.ndim];
            const ai: usize = @intCast(try a_st.byteOffset(idx));
            const bi: usize = @intCast(try b_st.byteOffset(idx));
            const av = _.data[ai];
            const bv = other.data[bi];
            switch (op) {
                '+' => out.data[flat] = av + bv,
                '-' => out.data[flat] = av - bv,
                '*' => out.data[flat] = av * bv,
                '/' => out.data[flat] = av / bv,
                'p' => out.data[flat] = std.math.pow(f64, av, bv),
                'm' => out.data[flat] = if (av > bv) av else bv,
                'n' => out.data[flat] = if (av < bv) av else bv,
                else => out.data[flat] = av,
            }
            flat = flat + 1;
            * = iter.advance();
        }
        return out;
    }

    pub fn add(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, '+'); }
    pub fn sub(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, '-'); }
    pub fn mul(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, '*'); }
    pub fn div(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, '/'); }
    pub fn pow(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, 'p'); }
    pub fn maximum(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, 'm'); }
    pub fn minimum(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 { return _.broadcastBinary(allocator, other, 'n'); }

    // Scalar & Unary operations
    pub fn addScalar(allocator: std.mem.Allocator, s: f64): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = out.data[i] + s; i = i + 1; }
        return out;
    }

    pub fn scale(allocator: std.mem.Allocator, s: f64): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = out.data[i] * s; i = i + 1; }
        return out;
    }

    pub fn neg(allocator: std.mem.Allocator): !NdArrayF64 {
        return _.scale(allocator, -1.0);
    }

    pub fn abs(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @abs(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn sqrt(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @sqrt(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn exp(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @exp(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn log(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @log(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn sin(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @sin(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn cos(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = @cos(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn tanh(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) { out.data[i] = std.math.tanh(out.data[i]); i = i + 1; }
        return out;
    }

    pub fn clip(allocator: std.mem.Allocator, lo: f64, hi: f64): !NdArrayF64 {
        let out = try _.clone(allocator);
        let i: usize = 0;
        while (i < out.data.len) {
            if (out.data[i] < lo) { out.data[i] = lo; }
            if (out.data[i] > hi) { out.data[i] = hi; }
            i = i + 1;
        }
        return out;
    }

    // Reductions & Statistics
    pub fn sum(): f64 {
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc + _.data[i]; i = i + 1; }
        return acc;
    }

    pub fn prod(): f64 {
        let acc: f64 = 1.0;
        let i: usize = 0;
        while (i < _.data.len) { acc = acc * _.data[i]; i = i + 1; }
        return acc;
    }

    pub fn mean(): f64 {
        if (_.data.len == 0) { return 0.0; }
        return _.sum() / @as(f64, @floatFromInt(_.data.len));
    }

    pub fn variance(ddof: usize): f64 {
        if (_.data.len <= ddof) { return 0.0; }
        const m = _.mean();
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) {
            const d = _.data[i] - m;
            acc = acc + d * d;
            i = i + 1;
        }
        return acc / @as(f64, @floatFromInt(_.data.len - ddof));
    }

    pub fn stdDev(ddof: usize): f64 {
        return @sqrt(_.variance(ddof));
    }

    pub fn min(): !f64 {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] < m) { m = _.data[i]; }
            i = i + 1;
        }
        return m;
    }

    pub fn max(): !f64 {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let m = _.data[0];
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] > m) { m = _.data[i]; }
            i = i + 1;
        }
        return m;
    }

    pub fn argmin(): !usize {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let best: usize = 0;
        let i: usize = 1;
        while (i < _.data.len) {
            if (_.data[i] < _.data[best]) { best = i; }
            i = i + 1;
        }
        return best;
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

    pub fn ptp(): !f64 {
        const hi = try _.max();
        const lo = try _.min();
        return hi - lo;
    }

    pub fn cumsum(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, Shape.d1(_.data.len));
        let acc: f64 = 0.0;
        let i: usize = 0;
        while (i < _.data.len) {
            acc = acc + _.data[i];
            out.data[i] = acc;
            i = i + 1;
        }
        return out;
    }

    pub fn diff1D(allocator: std.mem.Allocator): !NdArrayF64 {
        if (_.data.len <= 1) {
            return NdArrayF64.zeros(allocator, Shape.d1(0));
        }
        let out = try NdArrayF64.zeros(allocator, Shape.d1(_.data.len - 1));
        let i: usize = 0;
        while (i < out.data.len) {
            out.data[i] = _.data[i + 1] - _.data[i];
            i = i + 1;
        }
        return out;
    }

    pub fn sumAxis0(allocator: std.mem.Allocator): !NdArrayF64 {
        if (_.shape.ndim != 2) { return NumpyErr.DimensionMismatch; }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, Shape.d1(cols));
        let r: usize = 0;
        while (r < rows) {
            let c: usize = 0;
            while (c < cols) {
                out.data[c] = out.data[c] + _.data[r * cols + c];
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }

    pub fn sumAxis1(allocator: std.mem.Allocator): !NdArrayF64 {
        if (_.shape.ndim != 2) { return NumpyErr.DimensionMismatch; }
        const rows = _.shape.dims[0];
        const cols = _.shape.dims[1];
        let out = try NdArrayF64.zeros(allocator, Shape.d1(rows));
        let r: usize = 0;
        while (r < rows) {
            let acc: f64 = 0.0;
            let c: usize = 0;
            while (c < cols) {
                acc = acc + _.data[r * cols + c];
                c = c + 1;
            }
            out.data[r] = acc;
            r = r + 1;
        }
        return out;
    }

    pub fn meanAxis0(allocator: std.mem.Allocator): !NdArrayF64 {
        let s = try _.sumAxis0(allocator);
        if (_.shape.dims[0] > 0) {
            const inv = 1.0 / @as(f64, @floatFromInt(_.shape.dims[0]));
            let i: usize = 0;
            while (i < s.data.len) { s.data[i] = s.data[i] * inv; i = i + 1; }
        }
        return s;
    }

    pub fn meanAxis1(allocator: std.mem.Allocator): !NdArrayF64 {
        let s = try _.sumAxis1(allocator);
        if (_.shape.dims[1] > 0) {
            const inv = 1.0 / @as(f64, @floatFromInt(_.shape.dims[1]));
            let i: usize = 0;
            while (i < s.data.len) { s.data[i] = s.data[i] * inv; i = i + 1; }
        }
        return s;
    }

    // Sorting, Searching & Comparison
    pub fn sorted(allocator: std.mem.Allocator): !NdArrayF64 {
        let out = try _.flatten(allocator);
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

    pub fn argsort(allocator: std.mem.Allocator): ![]usize {
        let idx = try unsafe { allocator.alloc(usize, _.data.len) };
        let i: usize = 0;
        while (i < _.data.len) { idx[i] = i; i = i + 1; }
        i = 1;
        while (i < idx.len) {
            const key_idx = idx[i];
            const key_val = _.data[key_idx];
            let j: usize = i;
            while (j > 0 && _.data[idx[j - 1]] > key_val) {
                idx[j] = idx[j - 1];
                j = j - 1;
            }
            idx[j] = key_idx;
            i = i + 1;
        }
        return idx;
    }

    pub fn searchsorted(val: f64, side: NpySearchSide): usize {
        let lo: usize = 0;
        let hi: usize = _.data.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cond = if (side == NpySearchSide.Left) _.data[mid] < val else _.data[mid] <= val;
            if (cond) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    pub fn median(allocator: std.mem.Allocator): !f64 {
        if (_.data.len == 0) { return NumpyErr.InvalidValue; }
        let s = try _.sorted(allocator);
        defer s.deinit();
        const n = s.data.len;
        if ((n & 1) == 1) {
            return s.data[n / 2];
        }
        return 0.5 * (s.data[n / 2 - 1] + s.data[n / 2]);
    }

    pub fn percentile(allocator: std.mem.Allocator, q: f64): !f64 {
        if (_.data.len == 0 || q < 0.0 || q > 100.0) { return NumpyErr.InvalidValue; }
        let s = try _.sorted(allocator);
        defer s.deinit();
        if (s.data.len == 1) { return s.data[0]; }
        const pos = (q / 100.0) * @as(f64, @floatFromInt(s.data.len - 1));
        const lo: usize = @intFromFloat(@floor(pos));
        const hi: usize = @intFromFloat(@ceil(pos));
        const frac = pos - @as(f64, @floatFromInt(lo));
        return s.data[lo] * (1.0 - frac) + s.data[hi] * frac;
    }

    pub fn allClose(other: NdArrayF64, rtol: f64, atol: f64): bool {
        if (!_.shape.equals(other.shape)) { return false; }
        let i: usize = 0;
        while (i < _.data.len) {
            const diff = @abs(_.data[i] - other.data[i]);
            const tol = atol + rtol * @abs(other.data[i]);
            if (diff > tol) { return false; }
            i = i + 1;
        }
        return true;
    }

    pub fn concatenate1D(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 {
        if (_.shape.ndim != 1 || other.shape.ndim != 1) {
            return NumpyErr.DimensionMismatch;
        }
        const total = _.data.len + other.data.len;
        let buf = try unsafe { allocator.alloc(f64, total) };
        @memcpy(buf[0.._.data.len], _.data);
        @memcpy(buf[_.data.len..total], other.data);
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: Shape.d1(total),
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub fn vstack(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 {
        if (_.shape.ndim != 2 || other.shape.ndim != 2 || _.shape.dims[1] != other.shape.dims[1]) {
            return NumpyErr.ShapeMismatch;
        }
        const cols = _.shape.dims[1];
        const rows = _.shape.dims[0] + other.shape.dims[0];
        let buf = try unsafe { allocator.alloc(f64, rows * cols) };
        @memcpy(buf[0.._.data.len], _.data);
        @memcpy(buf[_.data.len..(rows * cols)], other.data);
        return NdArrayF64 {
            data: buf,
            allocator: allocator,
            shape: Shape.d2(rows, cols),
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub fn hstack(allocator: std.mem.Allocator, other: NdArrayF64): !NdArrayF64 {
        if (_.shape.ndim != 2 || other.shape.ndim != 2 || _.shape.dims[0] != other.shape.dims[0]) {
            return NumpyErr.ShapeMismatch;
        }
        const rows = _.shape.dims[0];
        const c1 = _.shape.dims[1];
        const c2 = other.shape.dims[1];
        const cols = c1 + c2;
        let out = try NdArrayF64.zeros(allocator, Shape.d2(rows, cols));
        let r: usize = 0;
        while (r < rows) {
            let c: usize = 0;
            while (c < c1) {
                out.data[r * cols + c] = _.data[r * c1 + c];
                c = c + 1;
            }
            c = 0;
            while (c < c2) {
                out.data[r * cols + c1 + c] = other.data[r * c2 + c];
                c = c + 1;
            }
            r = r + 1;
        }
        return out;
    }
}
