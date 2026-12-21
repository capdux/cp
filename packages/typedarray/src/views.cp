import {
    MAX_ARRAY_LENGTH,
    clampUint8,
    packI8,
    unpackI8,
    packU8,
    unpackU8,
    packI16,
    unpackI16,
    packU16,
    unpackU16,
    packI32,
    unpackI32,
    packU32,
    unpackU32,
    packF32,
    unpackF32,
    packF64,
    unpackF64,
} from "./codec.cp";
import { TypedArrayError, ArrayBuffer, normalizeSubarrayRange } from "./buffer.cp";
const std = @import("std");

pub fn validateViewBounds(
    buffer_byte_length: usize,
    bytes_per_element: usize,
    byte_offset: usize,
    element_length: usize?,
): !struct { byte_length: usize, length: usize } {
    if (byte_offset > buffer_byte_length) {
        return TypedArrayError.ByteOffsetOutOfRange;
    }
    if (byte_offset % bytes_per_element != 0) {
        return TypedArrayError.UnalignedByteOffset;
    }
    let byte_len: usize = 0;
    let elem_len: usize = 0;
    if (len := element_length) {
        elem_len = len;
        byte_len = len * bytes_per_element;
    } else {
        byte_len = buffer_byte_length - byte_offset;
        if (byte_len % bytes_per_element != 0) {
            return TypedArrayError.UnalignedByteLength;
        }
        elem_len = byte_len / bytes_per_element;
    }
    if (byte_offset + byte_len > buffer_byte_length) {
        return TypedArrayError.OutOfBounds;
    }
    return .{ .byte_length = byte_len, .length = elem_len };
}

fn copyOverlappingBytes(dst_buf: []u8, dst_off: usize, src_buf: []const u8, src_off: usize, count: usize) {
    if (count == 0) {
        return;
    }
    const same_buf = unsafe { @intFromPtr(dst_buf.ptr) == @intFromPtr(src_buf.ptr) };
    if (same_buf and dst_off > src_off and dst_off < src_off + count) {
        let i: usize = count;
        while (i > 0) {
            i -= 1;
            dst_buf[dst_off + i] = src_buf[src_off + i];
        }
        return;
    }
    let i: usize = 0;
    while (i < count) {
        dst_buf[dst_off + i] = src_buf[src_off + i];
        i += 1;
    }
}

pub fn TypedArray(comptime ElemT: type, comptime clamped_u8: bool): type {
    return struct {
        const Self = @This();
        pub const BYTES_PER_ELEMENT: usize = @sizeOf(ElemT);

        pub buffer: *ArrayBuffer,
        pub byteOffset: usize,
        pub byteLength: usize,
        pub length: usize,
        owns_buffer: bool,
        allocator: std.mem.Allocator?,

        pub fn init(allocator: std.mem.Allocator, len: usize): !Self {
            if (len > MAX_ARRAY_LENGTH) {
                return TypedArrayError.TooLarge;
            }
            const byte_len = len * BYTES_PER_ELEMENT;
            let buf_ptr = unsafe { allocator.create(ArrayBuffer) } catch return TypedArrayError.OutOfMemory;
            buf_ptr.* = ArrayBuffer.init(allocator, byte_len) catch |err| {
                unsafe { allocator.destroy(buf_ptr); }
                return err;
            };
            return Self{
                .buffer = buf_ptr,
                .byteOffset = 0,
                .byteLength = byte_len,
                .length = len,
                .owns_buffer = true,
                .allocator = allocator,
            };
        }

        pub static fn fromSlice(allocator: std.mem.Allocator, values: []const ElemT): !Self {
            let arr = try Self.init(allocator, values.len);
            let i: usize = 0;
            while (i < values.len) {
                arr.setAt(i, values[i]);
                i += 1;
            }
            return arr;
        }

        pub static fn fromFloatSliceClamped(allocator: std.mem.Allocator, values: []const f64): !Self {
            let arr = try Self.init(allocator, values.len);
            let i: usize = 0;
            while (i < values.len) {
                arr.setClamped(i, values[i]);
                i += 1;
            }
            return arr;
        }

        pub static fn fromBuffer(buf: *ArrayBuffer, byte_offset: usize, elem_len: usize?): !Self {
            const bounds = try validateViewBounds(buf.byteLength, BYTES_PER_ELEMENT, byte_offset, elem_len);
            return Self{
                .buffer = buf,
                .byteOffset = byte_offset,
                .byteLength = bounds.byte_length,
                .length = bounds.length,
                .owns_buffer = false,
                .allocator = null,
            };
        }

        pub fn get(index: usize): ElemT? {
            if (index >= _.length) {
                return null;
            }
            const off = _.byteOffset + index * BYTES_PER_ELEMENT;
            const slice = _.buffer.bytes[off .. off + BYTES_PER_ELEMENT];
            if (comptime ElemT == i8) {
                return unpackI8(slice);
            } else if (comptime ElemT == u8) {
                return unpackU8(slice);
            } else if (comptime ElemT == i16) {
                return unpackI16(slice);
            } else if (comptime ElemT == u16) {
                return unpackU16(slice);
            } else if (comptime ElemT == i32) {
                return unpackI32(slice);
            } else if (comptime ElemT == u32) {
                return unpackU32(slice);
            } else if (comptime ElemT == f32) {
                return unpackF32(slice);
            } else if (comptime ElemT == f64) {
                return unpackF64(slice);
            } else {
                @compileError("unsupported TypedArray element type");
            }
        }

        pub fn setAt(*_, index: usize, value: ElemT) {
            if (index >= _.length) {
                return;
            }
            const off = _.byteOffset + index * BYTES_PER_ELEMENT;
            if (comptime ElemT == i8) {
                const b = packI8(value);
                @memcpy(_.buffer.bytes[off .. off + 1], &b);
            } else if (comptime ElemT == u8) {
                const b = packU8(value);
                @memcpy(_.buffer.bytes[off .. off + 1], &b);
            } else if (comptime ElemT == i16) {
                const b = packI16(value);
                @memcpy(_.buffer.bytes[off .. off + 2], &b);
            } else if (comptime ElemT == u16) {
                const b = packU16(value);
                @memcpy(_.buffer.bytes[off .. off + 2], &b);
            } else if (comptime ElemT == i32) {
                const b = packI32(value);
                @memcpy(_.buffer.bytes[off .. off + 4], &b);
            } else if (comptime ElemT == u32) {
                const b = packU32(value);
                @memcpy(_.buffer.bytes[off .. off + 4], &b);
            } else if (comptime ElemT == f32) {
                const b = packF32(value);
                @memcpy(_.buffer.bytes[off .. off + 4], &b);
            } else if (comptime ElemT == f64) {
                const b = packF64(value);
                @memcpy(_.buffer.bytes[off .. off + 8], &b);
            }
        }

        pub fn setClamped(*_, index: usize, value: f64) {
            if (comptime !clamped_u8) {
                return;
            }
            if (index >= _.length) {
                return;
            }
            const clamped = clampUint8(value);
            _.buffer.bytes[_.byteOffset + index] = clamped;
        }

        pub fn set(*_, other: *const Self, offset: usize): !void {
            if (offset + other.length > _.length) {
                return TypedArrayError.OutOfBounds;
            }
            const dst_off = _.byteOffset + offset * BYTES_PER_ELEMENT;
            const count = other.length * BYTES_PER_ELEMENT;
            copyOverlappingBytes(_.buffer.bytes, dst_off, other.buffer.bytes, other.byteOffset, count);
        }

        pub fn setSlice(*_, values: []const ElemT, offset: usize): !void {
            if (offset + values.len > _.length) {
                return TypedArrayError.OutOfBounds;
            }
            let i: usize = 0;
            while (i < values.len) {
                _.setAt(offset + i, values[i]);
                i += 1;
            }
        }

        pub fn subarray(start_arg: isize?, end_arg: isize?): Self {
            const r = normalizeSubarrayRange(_.length, start_arg, end_arg);
            return Self{
                .buffer = _.buffer,
                .byteOffset = _.byteOffset + r.start * BYTES_PER_ELEMENT,
                .byteLength = r.length * BYTES_PER_ELEMENT,
                .length = r.length,
                .owns_buffer = false,
                .allocator = null,
            };
        }

        pub fn deinit(*_) {
            if (_.owns_buffer) {
                if (alloc := _.allocator) {
                    _.buffer.deinit();
                    unsafe { alloc.destroy(_.buffer); }
                }
            }
            _.owns_buffer = false;
            _.length = 0;
            _.byteLength = 0;
        }
    };
}

pub const Int8Array = TypedArray(i8, false);
pub const Uint8Array = TypedArray(u8, false);
pub const Uint8ClampedArray = TypedArray(u8, true);
pub const Int16Array = TypedArray(i16, false);
pub const Uint16Array = TypedArray(u16, false);
pub const Int32Array = TypedArray(i32, false);
pub const Uint32Array = TypedArray(u32, false);
pub const Float32Array = TypedArray(f32, false);
pub const Float64Array = TypedArray(f64, false);
