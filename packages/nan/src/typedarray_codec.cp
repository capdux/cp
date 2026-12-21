// nan::typedarray_codec — Full ArrayBuffer, DataView, and multi-type TypedArray codecs
const std = @import("std");
import { NanTypedArrayKind, typedArrayElementSize } from "./buffer_typedarray.cp";

/// Owned `v8::ArrayBuffer` backing store with detach/neuter semantics.
pub struct NanArrayBuffer {
    pub bytes: []u8,
    pub detached: bool,
    pub shared: bool,

    pub static fn alloc(allocator: std.mem.Allocator, byte_length: usize): !NanArrayBuffer {
        let mem = try unsafe { allocator.alloc(u8, byte_length) };
        @memset(mem, 0);
        return NanArrayBuffer{
            bytes: mem,
            detached: false,
            shared: false,
        };
    }

    pub static fn allocShared(allocator: std.mem.Allocator, byte_length: usize): !NanArrayBuffer {
        let mem = try unsafe { allocator.alloc(u8, byte_length) };
        @memset(mem, 0);
        return NanArrayBuffer{
            bytes: mem,
            detached: false,
            shared: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (!_.detached and _.bytes.len > 0) {
            unsafe { allocator.free(_.bytes); }
            _.bytes = "";
            _.detached = true;
        }
    }

    pub fn byteLength(): usize {
        if (_.detached) return 0;
        return _.bytes.len;
    }

    pub fn isDetached(): bool {
        return _.detached;
    }

    pub fn detach(*_, allocator: std.mem.Allocator) {
        if (!_.detached and !_.shared) {
            if (_.bytes.len > 0) unsafe { allocator.free(_.bytes); }
            _.bytes = "";
            _.detached = true;
        }
    }
}

/// Mutable `DataView` over a `NanArrayBuffer` supporting little- and big-endian numeric codecs.
pub struct NanDataView {
    pub buf: []u8,
    pub byte_offset: usize,
    pub byte_length: usize,

    pub static fn init(ab: *NanArrayBuffer, offset: usize, length: usize): NanDataView {
        if (ab.detached or offset >= ab.bytes.len) {
            return NanDataView{ buf: "", byte_offset: 0, byte_length: 0 };
        }
        let avail = ab.bytes.len - offset;
        let clamped = if (length > avail) avail else length;
        return NanDataView{
            buf: ab.bytes[offset .. offset + clamped],
            byte_offset: offset,
            byte_length: clamped,
        };
    }

    pub fn getInt8(off: usize): i8? {
        if (off >= _.buf.len) return null;
        return @bitCast(_.buf[off]);
    }

    pub fn setInt8(*_, off: usize, v: i8): bool {
        if (off >= _.buf.len) return false;
        _.buf[off] = @bitCast(v);
        return true;
    }

    pub fn getUint8(off: usize): u8? {
        if (off >= _.buf.len) return null;
        return _.buf[off];
    }

    pub fn setUint8(*_, off: usize, v: u8): bool {
        if (off >= _.buf.len) return false;
        _.buf[off] = v;
        return true;
    }

    pub fn getInt16(off: usize, little_endian: bool): i16? {
        if (off + 2 > _.buf.len) return null;
        return std.mem.readInt(i16, _.buf[off .. off + 2][0..2], if (little_endian) .little else .big);
    }

    pub fn setInt16(*_, off: usize, v: i16, little_endian: bool): bool {
        if (off + 2 > _.buf.len) return false;
        std.mem.writeInt(i16, _.buf[off .. off + 2][0..2], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getUint16(off: usize, little_endian: bool): u16? {
        if (off + 2 > _.buf.len) return null;
        return std.mem.readInt(u16, _.buf[off .. off + 2][0..2], if (little_endian) .little else .big);
    }

    pub fn setUint16(*_, off: usize, v: u16, little_endian: bool): bool {
        if (off + 2 > _.buf.len) return false;
        std.mem.writeInt(u16, _.buf[off .. off + 2][0..2], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getInt32(off: usize, little_endian: bool): i32? {
        if (off + 4 > _.buf.len) return null;
        return std.mem.readInt(i32, _.buf[off .. off + 4][0..4], if (little_endian) .little else .big);
    }

    pub fn setInt32(*_, off: usize, v: i32, little_endian: bool): bool {
        if (off + 4 > _.buf.len) return false;
        std.mem.writeInt(i32, _.buf[off .. off + 4][0..4], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getUint32(off: usize, little_endian: bool): u32? {
        if (off + 4 > _.buf.len) return null;
        return std.mem.readInt(u32, _.buf[off .. off + 4][0..4], if (little_endian) .little else .big);
    }

    pub fn setUint32(*_, off: usize, v: u32, little_endian: bool): bool {
        if (off + 4 > _.buf.len) return false;
        std.mem.writeInt(u32, _.buf[off .. off + 4][0..4], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getFloat32(off: usize, little_endian: bool): f32? {
        let bits = _.getUint32(off, little_endian) orelse return null;
        return @bitCast(bits);
    }

    pub fn setFloat32(*_, off: usize, v: f32, little_endian: bool): bool {
        let bits: u32 = @bitCast(v);
        return _.setUint32(off, bits, little_endian);
    }

    pub fn getBigInt64(off: usize, little_endian: bool): i64? {
        if (off + 8 > _.buf.len) return null;
        return std.mem.readInt(i64, _.buf[off .. off + 8][0..8], if (little_endian) .little else .big);
    }

    pub fn setBigInt64(*_, off: usize, v: i64, little_endian: bool): bool {
        if (off + 8 > _.buf.len) return false;
        std.mem.writeInt(i64, _.buf[off .. off + 8][0..8], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getBigUint64(off: usize, little_endian: bool): u64? {
        if (off + 8 > _.buf.len) return null;
        return std.mem.readInt(u64, _.buf[off .. off + 8][0..8], if (little_endian) .little else .big);
    }

    pub fn setBigUint64(*_, off: usize, v: u64, little_endian: bool): bool {
        if (off + 8 > _.buf.len) return false;
        std.mem.writeInt(u64, _.buf[off .. off + 8][0..8], v, if (little_endian) .little else .big);
        return true;
    }

    pub fn getFloat64(off: usize, little_endian: bool): f64? {
        let bits = _.getBigUint64(off, little_endian) orelse return null;
        return @bitCast(bits);
    }

    pub fn setFloat64(*_, off: usize, v: f64, little_endian: bool): bool {
        let bits: u64 = @bitCast(v);
        return _.setBigUint64(off, bits, little_endian);
    }
}

/// Clamp an `i64` into `[0, 255]` (`Uint8ClampedArray` semantics).
pub fn clampUint8(v: i64): u8 {
    if (v <= 0) return 0;
    if (v >= 255) return 255;
    return @intCast(v);
}

/// Compute element count for a `TypedArray` view over `byte_len` bytes.
pub fn typedArrayElemCount(kind: NanTypedArrayKind, byte_len: usize): usize {
    return byte_len / typedArrayElementSize(kind);
}
