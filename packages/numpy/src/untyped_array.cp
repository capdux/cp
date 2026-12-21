// packages/numpy/src/untyped_array.cp — Untyped Dynamic-DType N-Dimensional Array (untyped_array.rs + slice_container.rs)

const std = @import("std");
import { NpyOrder, NpyTypes, NpyCasting, PyArrayFlags, NPY_ARRAY_WRITEABLE } from "./npyffi.cp";
import { DType, DTypeKind } from "./dtype.cp";
import { NumpyErr } from "./error.cp";
import { BorrowKey } from "./borrow.cp";
import { Shape, Strides, MAX_NDIM, NdIndexIter, resolveReshape } from "./shape_strides.cp";

pub struct UntypedArray {
    pub data: []u8;
    pub allocator: std.mem.Allocator;
    pub dtype: DType;
    pub shape: Shape;
    pub strides: Strides;
    pub flags: PyArrayFlags;
    pub owns_data: bool;

    pub static fn zeros(allocator: std.mem.Allocator, shape: Shape, dt: DType, order: NpyOrder): !UntypedArray {
        const total_elems = shape.size();
        const total_bytes = total_elems * dt.itemsize;
        let buf = try unsafe { allocator.alloc(u8, total_bytes) };
        @memset(buf, 0);
        const strides = shape.stridesForOrder(dt.itemsize, order);
        const flags = if (order == NpyOrder.FortranOrder) PyArrayFlags.defaultF() else PyArrayFlags.defaultC();
        return UntypedArray {
            data: buf,
            allocator: allocator,
            dtype: dt,
            shape: shape,
            strides: strides,
            flags: flags,
            owns_data: true,
        };
    }

    pub static fn fromRawBytes(
        allocator: std.mem.Allocator,
        raw: []const u8,
        shape: Shape,
        dt: DType,
    ): !UntypedArray {
        const expected = shape.size() * dt.itemsize;
        if (raw.len != expected) {
            return NumpyErr.ShapeMismatch;
        }
        let buf = try unsafe { allocator.alloc(u8, expected) };
        @memcpy(buf, raw);
        return UntypedArray {
            data: buf,
            allocator: allocator,
            dtype: dt,
            shape: shape,
            strides: shape.cStrides(dt.itemsize),
            flags: PyArrayFlags.defaultC(),
            owns_data: true,
        };
    }

    pub fn deinit(*_) {
        if (_.owns_data && _.data.len > 0) {
            unsafe { _.allocator.free(_.data); }
        }
        _.data = &.{};
        _.owns_data = false;
    }

    pub fn ndim(): usize { return _.shape.ndim; }
    pub fn len(): usize { return if (_.shape.ndim == 0) 0 else _.shape.dims[0]; }
    pub fn size(): usize { return _.shape.size(); }
    pub fn isEmpty(): bool { return _.shape.isEmpty(); }
    pub fn itemsize(): usize { return _.dtype.itemsize; }
    pub fn nbytes(): usize { return _.shape.size() * _.dtype.itemsize; }
    pub fn isCContiguous(): bool { return _.strides.isCContiguous(_.shape, _.dtype.itemsize); }
    pub fn isFContiguous(): bool { return _.strides.isFContiguous(_.shape, _.dtype.itemsize); }
    pub fn isWriteable(): bool { return _.flags.isWriteable(); }

    pub fn setWriteable(*_, writeable: bool) {
        if (writeable) {
            _.flags = _.flags.withFlag(NPY_ARRAY_WRITEABLE);
        } else {
            _.flags = _.flags.withoutFlag(NPY_ARRAY_WRITEABLE);
        }
    }

    pub fn borrowKey(): BorrowKey {
        const addr: usize = if (_.data.len > 0) unsafe { @intFromPtr(_.data.ptr) } else 0;
        return BorrowKey.fromStrided(addr, _.shape.asSlice(), _.strides.asSlice(), _.dtype.itemsize, addr);
    }

    pub fn elementOffset(indices: []const usize): !usize {
        if (indices.len != _.shape.ndim) {
            return NumpyErr.DimensionMismatch;
        }
        let off: isize = 0;
        let i: usize = 0;
        while (i < _.shape.ndim) {
            if (indices[i] >= _.shape.dims[i]) {
                return NumpyErr.IndexOutOfBounds;
            }
            off = off + @as(isize, @intCast(indices[i])) * _.strides.strides[i];
            i = i + 1;
        }
        if (off < 0) {
            return NumpyErr.IndexOutOfBounds;
        }
        const uoff: usize = @intCast(off);
        if (uoff + _.dtype.itemsize > _.data.len) {
            return NumpyErr.IndexOutOfBounds;
        }
        return uoff;
    }

    pub fn getElementBytes(indices: []const usize): ![]const u8 {
        const off = try _.elementOffset(indices);
        return _.data[off..(off + _.dtype.itemsize)];
    }

    pub fn setElementBytes(*_, indices: []const usize, elem: []const u8): !void {
        if (!_.isWriteable()) {
            return NumpyErr.NotWriteable;
        }
        if (elem.len != _.dtype.itemsize) {
            return NumpyErr.DTypeMismatch;
        }
        const off = try _.elementOffset(indices);
        @memcpy(_.data[off..(off + _.dtype.itemsize)], elem);
    }

    pub fn readF64(indices: []const usize): !f64 {
        const raw = try _.getElementBytes(indices);
        return decodeScalarAsF64(raw, _.dtype);
    }

    pub fn writeF64(*_, indices: []const usize, val: f64): !void {
        if (!_.isWriteable()) {
            return NumpyErr.NotWriteable;
        }
        const off = try _.elementOffset(indices);
        return encodeF64ToScalar(_.data[off..(off + _.dtype.itemsize)], _.dtype, val);
    }

    pub fn readI64(indices: []const usize): !i64 {
        const raw = try _.getElementBytes(indices);
        return decodeScalarAsI64(raw, _.dtype);
    }

    pub fn writeI64(*_, indices: []const usize, val: i64): !void {
        if (!_.isWriteable()) {
            return NumpyErr.NotWriteable;
        }
        const off = try _.elementOffset(indices);
        return encodeI64ToScalar(_.data[off..(off + _.dtype.itemsize)], _.dtype, val);
    }

    pub fn clone(allocator: std.mem.Allocator): !UntypedArray {
        let out = try UntypedArray.zeros(allocator, _.shape, _.dtype, NpyOrder.COrder);
        if (_.isCContiguous()) {
            @memcpy(out.data, _.data[0..out.data.len]);
            return out;
        }
        let iter = NdIndexIter.init(_.shape);
        let flat: usize = 0;
        while (!iter.done) {
            const idx = iter.current[0.._.shape.ndim];
            const src_bytes = try _.getElementBytes(idx);
            const dst_off = flat * _.dtype.itemsize;
            @memcpy(out.data[dst_off..(dst_off + _.dtype.itemsize)], src_bytes);
            flat = flat + 1;
            * = iter.advance();
        }
        return out;
    }

    pub fn reshape(*_, new_dims: []const isize): !void {
        if (!_.isCContiguous()) {
            return NumpyErr.NotContiguous;
        }
        const new_shape = try resolveReshape(_.size(), new_dims);
        _.shape = new_shape;
        _.strides = new_shape.cStrides(_.dtype.itemsize);
    }

    pub fn transposeInPlace(*_) {
        _.shape = _.shape.reversed();
        _.strides = _.strides.reversed();
    }

    pub fn swapAxesInPlace(*_, a: usize, b: usize): !void {
        _.shape = try _.shape.swapAxes(a, b);
        _.strides = try _.strides.swapAxes(a, b);
    }

    pub fn astype(allocator: std.mem.Allocator, target_dt: DType, casting: NpyCasting): !UntypedArray {
        if (!_.dtype.canCastTo(target_dt, casting)) {
            return NumpyErr.InvalidCast;
        }
        let out = try UntypedArray.zeros(allocator, _.shape, target_dt, NpyOrder.COrder);
        let iter = NdIndexIter.init(_.shape);
        let flat: usize = 0;
        while (!iter.done) {
            const idx = iter.current[0.._.shape.ndim];
            const val = try _.readF64(idx);
            const dst_off = flat * target_dt.itemsize;
            try encodeF64ToScalar(out.data[dst_off..(dst_off + target_dt.itemsize)], target_dt, val);
            flat = flat + 1;
            * = iter.advance();
        }
        return out;
    }

    pub fn fillBytes(*_, elem: []const u8): !void {
        if (!_.isWriteable()) {
            return NumpyErr.NotWriteable;
        }
        if (elem.len != _.dtype.itemsize) {
            return NumpyErr.DTypeMismatch;
        }
        let iter = NdIndexIter.init(_.shape);
        while (!iter.done) {
            const idx = iter.current[0.._.shape.ndim];
            try _.setElementBytes(idx, elem);
            * = iter.advance();
        }
    }
}

pub fn decodeScalarAsF64(raw: []const u8, dt: DType): !f64 {
    switch (dt.type_num) {
        NpyTypes.NpyBool => return if (raw[0] != 0) 1.0 else 0.0,
        NpyTypes.NpyByte => {
            const v: i8 = @bitCast(raw[0]);
            return @floatFromInt(v);
        },
        NpyTypes.NpyUbyte => return @floatFromInt(raw[0]),
        NpyTypes.NpyShort => return @floatFromInt(std.mem.readInt(i16, raw[0..2], .little)),
        NpyTypes.NpyUshort => return @floatFromInt(std.mem.readInt(u16, raw[0..2], .little)),
        NpyTypes.NpyInt => return @floatFromInt(std.mem.readInt(i32, raw[0..4], .little)),
        NpyTypes.NpyUint => return @floatFromInt(std.mem.readInt(u32, raw[0..4], .little)),
        NpyTypes.NpyLong, NpyTypes.NpyLongLong => return @floatFromInt(std.mem.readInt(i64, raw[0..8], .little)),
        NpyTypes.NpyUlong, NpyTypes.NpyULongLong => return @floatFromInt(std.mem.readInt(u64, raw[0..8], .little)),
        NpyTypes.NpyFloat => {
            const bits = std.mem.readInt(u32, raw[0..4], .little);
            const v: f32 = @bitCast(bits);
            return @floatCast(v);
        },
        NpyTypes.NpyDouble => {
            const bits = std.mem.readInt(u64, raw[0..8], .little);
            return @bitCast(bits);
        },
        else => return NumpyErr.DTypeMismatch,
    }
}

pub fn encodeF64ToScalar(dst: []u8, dt: DType, val: f64): !void {
    switch (dt.type_num) {
        NpyTypes.NpyBool => dst[0] = if (val != 0.0) 1 else 0,
        NpyTypes.NpyByte => {
            const iv: i8 = @intFromFloat(val);
            dst[0] = @bitCast(iv);
        },
        NpyTypes.NpyUbyte => dst[0] = @intFromFloat(val),
        NpyTypes.NpyShort => std.mem.writeInt(i16, dst[0..2], @intFromFloat(val), .little),
        NpyTypes.NpyUshort => std.mem.writeInt(u16, dst[0..2], @intFromFloat(val), .little),
        NpyTypes.NpyInt => std.mem.writeInt(i32, dst[0..4], @intFromFloat(val), .little),
        NpyTypes.NpyUint => std.mem.writeInt(u32, dst[0..4], @intFromFloat(val), .little),
        NpyTypes.NpyLong, NpyTypes.NpyLongLong => std.mem.writeInt(i64, dst[0..8], @intFromFloat(val), .little),
        NpyTypes.NpyUlong, NpyTypes.NpyULongLong => std.mem.writeInt(u64, dst[0..8], @intFromFloat(val), .little),
        NpyTypes.NpyFloat => {
            const fv: f32 = @floatCast(val);
            std.mem.writeInt(u32, dst[0..4], @bitCast(fv), .little);
        },
        NpyTypes.NpyDouble => std.mem.writeInt(u64, dst[0..8], @bitCast(val), .little),
        else => return NumpyErr.DTypeMismatch,
    }
}

pub fn decodeScalarAsI64(raw: []const u8, dt: DType): !i64 {
    switch (dt.type_num) {
        NpyTypes.NpyBool => return if (raw[0] != 0) 1 else 0,
        NpyTypes.NpyByte => {
            const v: i8 = @bitCast(raw[0]);
            return @as(i64, v);
        },
        NpyTypes.NpyUbyte => return @as(i64, raw[0]),
        NpyTypes.NpyShort => return @as(i64, std.mem.readInt(i16, raw[0..2], .little)),
        NpyTypes.NpyUshort => return @as(i64, std.mem.readInt(u16, raw[0..2], .little)),
        NpyTypes.NpyInt => return @as(i64, std.mem.readInt(i32, raw[0..4], .little)),
        NpyTypes.NpyUint => return @as(i64, std.mem.readInt(u32, raw[0..4], .little)),
        NpyTypes.NpyLong, NpyTypes.NpyLongLong => return std.mem.readInt(i64, raw[0..8], .little),
        NpyTypes.NpyUlong, NpyTypes.NpyULongLong => return @intCast(std.mem.readInt(u64, raw[0..8], .little)),
        NpyTypes.NpyFloat => {
            const bits = std.mem.readInt(u32, raw[0..4], .little);
            const v: f32 = @bitCast(bits);
            return @intFromFloat(v);
        },
        NpyTypes.NpyDouble => {
            const bits = std.mem.readInt(u64, raw[0..8], .little);
            const v: f64 = @bitCast(bits);
            return @intFromFloat(v);
        },
        else => return NumpyErr.DTypeMismatch,
    }
}

pub fn encodeI64ToScalar(dst: []u8, dt: DType, val: i64): !void {
    switch (dt.type_num) {
        NpyTypes.NpyBool => dst[0] = if (val != 0) 1 else 0,
        NpyTypes.NpyByte => {
            const iv: i8 = @intCast(val);
            dst[0] = @bitCast(iv);
        },
        NpyTypes.NpyUbyte => dst[0] = @intCast(val),
        NpyTypes.NpyShort => std.mem.writeInt(i16, dst[0..2], @intCast(val), .little),
        NpyTypes.NpyUshort => std.mem.writeInt(u16, dst[0..2], @intCast(val), .little),
        NpyTypes.NpyInt => std.mem.writeInt(i32, dst[0..4], @intCast(val), .little),
        NpyTypes.NpyUint => std.mem.writeInt(u32, dst[0..4], @intCast(val), .little),
        NpyTypes.NpyLong, NpyTypes.NpyLongLong => std.mem.writeInt(i64, dst[0..8], val, .little),
        NpyTypes.NpyUlong, NpyTypes.NpyULongLong => std.mem.writeInt(u64, dst[0..8], @intCast(val), .little),
        NpyTypes.NpyFloat => {
            const fv: f32 = @floatFromInt(val);
            std.mem.writeInt(u32, dst[0..4], @bitCast(fv), .little);
        },
        NpyTypes.NpyDouble => {
            const dv: f64 = @floatFromInt(val);
            std.mem.writeInt(u64, dst[0..8], @bitCast(dv), .little);
        },
        else => return NumpyErr.DTypeMismatch,
    }
}
