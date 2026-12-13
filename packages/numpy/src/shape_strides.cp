// packages/numpy/src/shape_strides.cp — N-Dimensional Shape, Strides, Broadcasting, Slicing & Index Iteration

const std = @import("std");
import { NpyOrder } from "./npyffi.cp";
import { NumpyErr } from "./error.cp";

pub const MAX_NDIM: usize = 8;

pub struct Shape {
    pub dims: [MAX_NDIM]usize;
    pub ndim: usize;

    pub static fn scalar(): Shape {
        return Shape { dims: std.mem.zeroes([MAX_NDIM]usize), ndim: 0 };
    }

    pub static fn d1(n0: usize): Shape {
        let s = Shape.scalar();
        s.ndim = 1;
        s.dims[0] = n0;
        return s;
    }

    pub static fn d2(n0: usize, n1: usize): Shape {
        let s = Shape.scalar();
        s.ndim = 2;
        s.dims[0] = n0;
        s.dims[1] = n1;
        return s;
    }

    pub static fn d3(n0: usize, n1: usize, n2: usize): Shape {
        let s = Shape.scalar();
        s.ndim = 3;
        s.dims[0] = n0;
        s.dims[1] = n1;
        s.dims[2] = n2;
        return s;
    }

    pub static fn d4(n0: usize, n1: usize, n2: usize, n3: usize): Shape {
        let s = Shape.scalar();
        s.ndim = 4;
        s.dims[0] = n0;
        s.dims[1] = n1;
        s.dims[2] = n2;
        s.dims[3] = n3;
        return s;
    }

    pub static fn fromSlice(slice: []const usize): !Shape {
        if (slice.len > MAX_NDIM) {
            return NumpyErr.DimensionMismatch;
        }
        let s = Shape.scalar();
        s.ndim = slice.len;
        let i: usize = 0;
        while (i < slice.len) {
            s.dims[i] = slice[i];
            i = i + 1;
        }
        return s;
    }

    pub fn asSlice(): []const usize {
        return _.dims[0.._.ndim];
    }

    pub fn size(): usize {
        if (_.ndim == 0) { return 1; }
        let prod: usize = 1;
        let i: usize = 0;
        while (i < _.ndim) {
            prod = prod * _.dims[i];
            i = i + 1;
        }
        return prod;
    }

    pub fn isEmpty(): bool {
        return _.size() == 0;
    }

    pub fn equals(other: Shape): bool {
        if (_.ndim != other.ndim) { return false; }
        let i: usize = 0;
        while (i < _.ndim) {
            if (_.dims[i] != other.dims[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    pub fn normalizeAxis(axis: isize): !usize {
        const nd: isize = @intCast(_.ndim);
        const norm: isize = if (axis < 0) axis + nd else axis;
        if (norm < 0 || norm >= nd) {
            return NumpyErr.InvalidAxis;
        }
        return @intCast(norm);
    }

    pub fn cStrides(itemsize: usize): Strides {
        let st = Strides.empty(_.ndim);
        if (_.ndim == 0) { return st; }
        let acc: isize = @intCast(itemsize);
        let i: usize = _.ndim;
        while (i > 0) {
            i = i - 1;
            st.strides[i] = acc;
            acc = acc * @as(isize, @intCast(_.dims[i]));
        }
        return st;
    }

    pub fn fStrides(itemsize: usize): Strides {
        let st = Strides.empty(_.ndim);
        if (_.ndim == 0) { return st; }
        let acc: isize = @intCast(itemsize);
        let i: usize = 0;
        while (i < _.ndim) {
            st.strides[i] = acc;
            acc = acc * @as(isize, @intCast(_.dims[i]));
            i = i + 1;
        }
        return st;
    }

    pub fn stridesForOrder(itemsize: usize, order: NpyOrder): Strides {
        if (order == NpyOrder.FortranOrder) {
            return _.fStrides(itemsize);
        }
        return _.cStrides(itemsize);
    }

    pub fn squeeze(): Shape {
        let out = Shape.scalar();
        let i: usize = 0;
        while (i < _.ndim) {
            if (_.dims[i] != 1) {
                out.dims[out.ndim] = _.dims[i];
                out.ndim = out.ndim + 1;
            }
            i = i + 1;
        }
        return out;
    }

    pub fn expandDims(axis: usize): !Shape {
        if (_.ndim >= MAX_NDIM || axis > _.ndim) {
            return NumpyErr.InvalidAxis;
        }
        let out = Shape.scalar();
        out.ndim = _.ndim + 1;
        let i: usize = 0;
        while (i < axis) {
            out.dims[i] = _.dims[i];
            i = i + 1;
        }
        out.dims[axis] = 1;
        while (i < _.ndim) {
            out.dims[i + 1] = _.dims[i];
            i = i + 1;
        }
        return out;
    }

    pub fn reversed(): Shape {
        let out = Shape.scalar();
        out.ndim = _.ndim;
        let i: usize = 0;
        while (i < _.ndim) {
            out.dims[i] = _.dims[_.ndim - 1 - i];
            i = i + 1;
        }
        return out;
    }

    pub fn swapAxes(a: usize, b: usize): !Shape {
        if (a >= _.ndim || b >= _.ndim) {
            return NumpyErr.InvalidAxis;
        }
        let out = Shape { dims: _.dims, ndim: _.ndim };
        const tmp = out.dims[a];
        out.dims[a] = out.dims[b];
        out.dims[b] = tmp;
        return out;
    }

    pub fn permute(axes: []const usize): !Shape {
        if (axes.len != _.ndim) {
            return NumpyErr.InvalidAxis;
        }
        let seen = std.mem.zeroes([MAX_NDIM]bool);
        let out = Shape.scalar();
        out.ndim = _.ndim;
        let i: usize = 0;
        while (i < _.ndim) {
            const ax = axes[i];
            if (ax >= _.ndim || seen[ax]) {
                return NumpyErr.InvalidAxis;
            }
            seen[ax] = true;
            out.dims[i] = _.dims[ax];
            i = i + 1;
        }
        return out;
    }

    pub fn ravelIndex(indices: []const usize): !usize {
        if (indices.len != _.ndim) {
            return NumpyErr.DimensionMismatch;
        }
        let flat: usize = 0;
        let i: usize = 0;
        while (i < _.ndim) {
            if (indices[i] >= _.dims[i]) {
                return NumpyErr.IndexOutOfBounds;
            }
            flat = flat * _.dims[i] + indices[i];
            i = i + 1;
        }
        return flat;
    }

    pub fn unravelIndex(flat_in: usize, out_indices: []usize): !void {
        if (out_indices.len < _.ndim) {
            return NumpyErr.DimensionMismatch;
        }
        const total = _.size();
        if (flat_in >= total) {
            return NumpyErr.IndexOutOfBounds;
        }
        let rem = flat_in;
        let i: usize = _.ndim;
        while (i > 0) {
            i = i - 1;
            const d = _.dims[i];
            out_indices[i] = rem % d;
            rem = rem / d;
        }
    }

    pub fn broadcastWith(other: Shape): !Shape {
        const out_ndim = if (_.ndim > other.ndim) _.ndim else other.ndim;
        let out = Shape.scalar();
        out.ndim = out_ndim;
        let i: usize = 0;
        while (i < out_ndim) {
            const a_dim: usize = if (i < out_ndim - _.ndim) 1 else _.dims[i - (out_ndim - _.ndim)];
            const b_dim: usize = if (i < out_ndim - other.ndim) 1 else other.dims[i - (out_ndim - other.ndim)];
            if (a_dim == b_dim) {
                out.dims[i] = a_dim;
            } else if (a_dim == 1) {
                out.dims[i] = b_dim;
            } else if (b_dim == 1) {
                out.dims[i] = a_dim;
            } else {
                return NumpyErr.BroadcastFailed;
            }
            i = i + 1;
        }
        return out;
    }

    pub fn isBroadcastableTo(target: Shape): bool {
        if (_.ndim > target.ndim) { return false; }
        const pad = target.ndim - _.ndim;
        let i: usize = 0;
        while (i < _.ndim) {
            const src_d = _.dims[i];
            const dst_d = target.dims[pad + i];
            if (src_d != dst_d && src_d != 1) {
                return false;
            }
            i = i + 1;
        }
        return true;
    }
}

pub struct Strides {
    pub strides: [MAX_NDIM]isize;
    pub ndim: usize;

    pub static fn empty(ndim: usize): Strides {
        return Strides { strides: std.mem.zeroes([MAX_NDIM]isize), ndim: ndim };
    }

    pub static fn fromSlice(slice: []const isize): !Strides {
        if (slice.len > MAX_NDIM) {
            return NumpyErr.DimensionMismatch;
        }
        let st = Strides.empty(slice.len);
        let i: usize = 0;
        while (i < slice.len) {
            st.strides[i] = slice[i];
            i = i + 1;
        }
        return st;
    }

    pub fn asSlice(): []const isize {
        return _.strides[0.._.ndim];
    }

    pub fn byteOffset(indices: []const usize): !isize {
        if (indices.len != _.ndim) {
            return NumpyErr.DimensionMismatch;
        }
        let off: isize = 0;
        let i: usize = 0;
        while (i < _.ndim) {
            off = off + @as(isize, @intCast(indices[i])) * _.strides[i];
            i = i + 1;
        }
        return off;
    }

    pub fn isCContiguous(shape: Shape, itemsize: usize): bool {
        if (shape.isEmpty()) { return true; }
        let expected: isize = @intCast(itemsize);
        let i: usize = shape.ndim;
        while (i > 0) {
            i = i - 1;
            if (shape.dims[i] > 1) {
                if (_.strides[i] != expected) { return false; }
                expected = expected * @as(isize, @intCast(shape.dims[i]));
            }
        }
        return true;
    }

    pub fn isFContiguous(shape: Shape, itemsize: usize): bool {
        if (shape.isEmpty()) { return true; }
        let expected: isize = @intCast(itemsize);
        let i: usize = 0;
        while (i < shape.ndim) {
            if (shape.dims[i] > 1) {
                if (_.strides[i] != expected) { return false; }
                expected = expected * @as(isize, @intCast(shape.dims[i]));
            }
            i = i + 1;
        }
        return true;
    }

    pub fn reversed(): Strides {
        let out = Strides.empty(_.ndim);
        let i: usize = 0;
        while (i < _.ndim) {
            out.strides[i] = _.strides[_.ndim - 1 - i];
            i = i + 1;
        }
        return out;
    }

    pub fn swapAxes(a: usize, b: usize): !Strides {
        if (a >= _.ndim || b >= _.ndim) {
            return NumpyErr.InvalidAxis;
        }
        let out = Strides { strides: _.strides, ndim: _.ndim };
        const tmp = out.strides[a];
        out.strides[a] = out.strides[b];
        out.strides[b] = tmp;
        return out;
    }

    pub fn broadcastTo(src_shape: Shape, target_shape: Shape): !Strides {
        if (!src_shape.isBroadcastableTo(target_shape)) {
            return NumpyErr.BroadcastFailed;
        }
        let out = Strides.empty(target_shape.ndim);
        const pad = target_shape.ndim - src_shape.ndim;
        let i: usize = 0;
        while (i < src_shape.ndim) {
            if (src_shape.dims[i] == 1 && target_shape.dims[pad + i] > 1) {
                out.strides[pad + i] = 0;
            } else {
                out.strides[pad + i] = _.strides[i];
            }
            i = i + 1;
        }
        return out;
    }
}

pub struct SliceSpec {
    pub start: isize;
    pub stop: isize;
    pub step: isize;
    pub has_start: bool;
    pub has_stop: bool;

    pub static fn full(): SliceSpec {
        return SliceSpec { start: 0, stop: 0, step: 1, has_start: false, has_stop: false };
    }

    pub static fn range(start: isize, stop: isize): SliceSpec {
        return SliceSpec { start: start, stop: stop, step: 1, has_start: true, has_stop: true };
    }

    pub static fn stepped(start: isize, stop: isize, step: isize): SliceSpec {
        return SliceSpec { start: start, stop: stop, step: step, has_start: true, has_stop: true };
    }

    pub static fn every(step: isize): SliceSpec {
        return SliceSpec { start: 0, stop: 0, step: step, has_start: false, has_stop: false };
    }

    pub fn resolve(dim_len: usize): !ResolvedSlice {
        if (_.step == 0) {
            return NumpyErr.InvalidValue;
        }
        const n: isize = @intCast(dim_len);
        let s: isize = 0;
        let e: isize = 0;
        if (_.step > 0) {
            s = if (_.has_start) _.start else 0;
            e = if (_.has_stop) _.stop else n;
            if (s < 0) { s = s + n; }
            if (e < 0) { e = e + n; }
            if (s < 0) { s = 0; }
            if (s > n) { s = n; }
            if (e < 0) { e = 0; }
            if (e > n) { e = n; }
            const cnt: usize = if (e <= s) 0 else @intCast(@divTrunc(e - s + _.step - 1, _.step));
            return ResolvedSlice { start: s, step: _.step, len: cnt };
        } else {
            s = if (_.has_start) _.start else n - 1;
            e = if (_.has_stop) _.stop else -1;
            if (_.has_start && s < 0) { s = s + n; }
            if (_.has_stop && e < 0) { e = e + n; }
            if (s < -1) { s = -1; }
            if (s >= n) { s = n - 1; }
            if (e < -1) { e = -1; }
            if (e >= n) { e = n - 1; }
            const neg_step = -_.step;
            const cnt: usize = if (s <= e) 0 else @intCast(@divTrunc(s - e + neg_step - 1, neg_step));
            return ResolvedSlice { start: s, step: _.step, len: cnt };
        }
    }
}

pub struct ResolvedSlice {
    pub start: isize;
    pub step: isize;
    pub len: usize;

    pub fn indexAt(k: usize): usize {
        return @intCast(_.start + @as(isize, @intCast(k)) * _.step);
    }
}

pub struct NdIndexIter {
    pub shape: Shape;
    pub current: [MAX_NDIM]usize;
    pub done: bool;

    pub static fn init(shape: Shape): NdIndexIter {
        return NdIndexIter {
            shape: shape,
            current: std.mem.zeroes([MAX_NDIM]usize),
            done: shape.isEmpty(),
        };
    }

    pub fn next(*_): ([]const usize)? {
        if (_.done) { return null; }
        let i: usize = _.shape.ndim;
        if (i == 0) {
            _.done = true;
            return _.current[0..0];
        }
        // Snapshot current before advancing? Caller reads current slice; advance on subsequent call
        return _.current[0.._.shape.ndim];
    }

    pub fn advance(*_): bool {
        if (_.done) { return false; }
        if (_.shape.ndim == 0) {
            _.done = true;
            return false;
        }
        let i: usize = _.shape.ndim;
        while (i > 0) {
            i = i - 1;
            _.current[i] = _.current[i] + 1;
            if (_.current[i] < _.shape.dims[i]) {
                return true;
            }
            _.current[i] = 0;
        }
        _.done = true;
        return false;
    }
}

pub fn resolveReshape(total_size: usize, new_dims: []const isize): !Shape {
    if (new_dims.len > MAX_NDIM) {
        return NumpyErr.DimensionMismatch;
    }
    let infer_idx: (usize)? = null;
    let known_prod: usize = 1;
    let i: usize = 0;
    while (i < new_dims.len) {
        if (new_dims[i] < -1) {
            return NumpyErr.ShapeMismatch;
        }
        if (new_dims[i] == -1) {
            if (infer_idx != null) {
                return NumpyErr.ShapeMismatch;
            }
            infer_idx = i;
        } else {
            known_prod = known_prod * @as(usize, @intCast(new_dims[i]));
        }
        i = i + 1;
    }
    let out = Shape.scalar();
    out.ndim = new_dims.len;
    if (inf := infer_idx) {
        if (known_prod == 0 || (total_size % known_prod) != 0) {
            return NumpyErr.ShapeMismatch;
        }
        let j: usize = 0;
        while (j < new_dims.len) {
            if (j == inf) {
                out.dims[j] = total_size / known_prod;
            } else {
                out.dims[j] = @intCast(new_dims[j]);
            }
            j = j + 1;
        }
    } else {
        if (known_prod != total_size) {
            return NumpyErr.ShapeMismatch;
        }
        let j: usize = 0;
        while (j < new_dims.len) {
            out.dims[j] = @intCast(new_dims[j]);
            j = j + 1;
        }
    }
    return out;
}
