// Growable binary token serializer (lib/TokenWriter.js) backed by token-types
const std = @import("std");
import {
    UINT8,
    UINT16_LE,
    UINT16_BE,
    UINT24_LE,
    UINT24_BE,
    UINT32_LE,
    UINT32_BE,
    UINT64_LE,
    UINT64_BE,
    INT8,
    INT16_LE,
    INT16_BE,
    INT32_LE,
    INT32_BE,
    FLOAT32_LE,
    FLOAT32_BE,
    FLOAT64_LE,
    FLOAT64_BE,
} from "token-types";
import { StrtokError, getMaxBufferSize } from "./errors.cp";

export const DEFAULT_INITIAL_CAPACITY: usize = 1024;
export const MINIMUM_CAPACITY: usize = 16;

export struct TokenWriterOptions {
    initial_capacity: usize? = null,
    max_buffer_size: usize? = null,
}

/// Growable byte buffer for serializing tokens with reserve/patch support.
export struct TokenWriter {
    allocator: std.mem.Allocator,
    buffer: []u8,
    offset: usize,
    max_buffer_size: usize,

    pub static fn init(allocator: std.mem.Allocator, options: TokenWriterOptions): !TokenWriter {
        const max_sz = getMaxBufferSize(options.max_buffer_size);
        const cap_default = if (DEFAULT_INITIAL_CAPACITY < max_sz) DEFAULT_INITIAL_CAPACITY else max_sz;
        const requested = options.initial_capacity ?? cap_default;
        if (requested > max_sz) {
            return StrtokError.BufferSizeExceeded;
        }
        const min_cap = if (MINIMUM_CAPACITY > requested) MINIMUM_CAPACITY else requested;
        const init_cap = if (min_cap < max_sz) min_cap else max_sz;
        let buf = try unsafe { allocator.alloc(u8, init_cap) };
        @memset(buf, 0);
        return TokenWriter {
            allocator: allocator,
            buffer: buf,
            offset: 0,
            max_buffer_size: max_sz,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buffer); }
    }

    /// Number of bytes written so far.
    pub fn length(): usize {
        return _.offset;
    }

    /// Returns a read-only view of the written bytes without copying.
    pub fn asSlice(): []const u8 {
        return _.buffer[0.._.offset];
    }

    /// Returns a newly allocated copy of the written bytes.
    pub fn toUint8Array(allocator: std.mem.Allocator): ![]u8 {
        return try unsafe { allocator.dupe(u8, _.buffer[0.._.offset]) };
    }

    fn ensureCapacity(*_, extra: usize): !void {
        if (_.offset > std.math.maxInt(usize) - extra) {
            return StrtokError.BufferSizeExceeded;
        }
        const required = _.offset + extra;
        if (required > _.max_buffer_size) {
            return StrtokError.BufferSizeExceeded;
        }
        if (required <= _.buffer.len) {
            return;
        }
        let next_cap = if (_.buffer.len > 0) _.buffer.len else MINIMUM_CAPACITY;
        while (next_cap < required) {
            if (next_cap > _.max_buffer_size / 2) {
                next_cap = _.max_buffer_size;
                break;
            }
            next_cap *= 2;
        }
        let next_buf = try unsafe { _.allocator.alloc(u8, next_cap) };
        @memcpy(next_buf[0.._.offset], _.buffer[0.._.offset]);
        @memset(next_buf[_.offset..], 0);
        unsafe { _.allocator.free(_.buffer); }
        _.buffer = next_buf;
    }

    /// Reserves a zero-filled region and advances the write position. Returns start offset.
    pub fn reserve(*_, len: usize): !usize {
        const start = _.offset;
        try _.ensureCapacity(len);
        @memset(_.buffer[start..start + len], 0);
        _.offset += len;
        return start;
    }

    /// Appends raw bytes. Returns number of bytes written.
    pub fn writeBuffer(*_, data: []const u8): !usize {
        const start = _.offset;
        try _.ensureCapacity(data.len);
        @memcpy(_.buffer[start..start + data.len], data);
        _.offset += data.len;
        return data.len;
    }

    /// Alias for writeBuffer.
    pub fn writeBytes(*_, data: []const u8): !usize {
        return try _.writeBuffer(data);
    }

    /// Appends `len` zero bytes.
    pub fn writeZeros(*_, len: usize): !usize {
        * = try _.reserve(len);
        return len;
    }

    // Typed token writers powered by packages/token-types
    pub fn writeUint8(*_, val: u8): !usize { try _.ensureCapacity(1); * = UINT8.put(_.buffer, _.offset, val); _.offset += 1; return 1; }
    pub fn writeInt8(*_, val: i8): !usize { try _.ensureCapacity(1); * = INT8.put(_.buffer, _.offset, val); _.offset += 1; return 1; }
    pub fn writeUint16LE(*_, val: u16): !usize { try _.ensureCapacity(2); * = UINT16_LE.put(_.buffer, _.offset, val); _.offset += 2; return 2; }
    pub fn writeUint16BE(*_, val: u16): !usize { try _.ensureCapacity(2); * = UINT16_BE.put(_.buffer, _.offset, val); _.offset += 2; return 2; }
    pub fn writeInt16LE(*_, val: i16): !usize { try _.ensureCapacity(2); * = INT16_LE.put(_.buffer, _.offset, val); _.offset += 2; return 2; }
    pub fn writeInt16BE(*_, val: i16): !usize { try _.ensureCapacity(2); * = INT16_BE.put(_.buffer, _.offset, val); _.offset += 2; return 2; }
    pub fn writeUint24LE(*_, val: u32): !usize { try _.ensureCapacity(3); * = UINT24_LE.put(_.buffer, _.offset, val); _.offset += 3; return 3; }
    pub fn writeUint24BE(*_, val: u32): !usize { try _.ensureCapacity(3); * = UINT24_BE.put(_.buffer, _.offset, val); _.offset += 3; return 3; }
    pub fn writeUint32LE(*_, val: u32): !usize { try _.ensureCapacity(4); * = UINT32_LE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeUint32BE(*_, val: u32): !usize { try _.ensureCapacity(4); * = UINT32_BE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeInt32LE(*_, val: i32): !usize { try _.ensureCapacity(4); * = INT32_LE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeInt32BE(*_, val: i32): !usize { try _.ensureCapacity(4); * = INT32_BE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeUint64LE(*_, val: u64): !usize { try _.ensureCapacity(8); * = UINT64_LE.put(_.buffer, _.offset, val); _.offset += 8; return 8; }
    pub fn writeUint64BE(*_, val: u64): !usize { try _.ensureCapacity(8); * = UINT64_BE.put(_.buffer, _.offset, val); _.offset += 8; return 8; }
    pub fn writeFloat32LE(*_, val: f32): !usize { try _.ensureCapacity(4); * = FLOAT32_LE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeFloat32BE(*_, val: f32): !usize { try _.ensureCapacity(4); * = FLOAT32_BE.put(_.buffer, _.offset, val); _.offset += 4; return 4; }
    pub fn writeFloat64LE(*_, val: f64): !usize { try _.ensureCapacity(8); * = FLOAT64_LE.put(_.buffer, _.offset, val); _.offset += 8; return 8; }
    pub fn writeFloat64BE(*_, val: f64): !usize { try _.ensureCapacity(8); * = FLOAT64_BE.put(_.buffer, _.offset, val); _.offset += 8; return 8; }

    fn checkPatchRange(patch_offset: usize, len: usize): !void {
        if (patch_offset > _.offset || len > _.offset - patch_offset) {
            return StrtokError.InvalidPatchRange;
        }
    }

    pub fn patchUint8(*_, patch_offset: usize, val: u8): !void { try _.checkPatchRange(patch_offset, 1); * = UINT8.put(_.buffer, patch_offset, val); }
    pub fn patchUint16LE(*_, patch_offset: usize, val: u16): !void { try _.checkPatchRange(patch_offset, 2); * = UINT16_LE.put(_.buffer, patch_offset, val); }
    pub fn patchUint16BE(*_, patch_offset: usize, val: u16): !void { try _.checkPatchRange(patch_offset, 2); * = UINT16_BE.put(_.buffer, patch_offset, val); }
    pub fn patchUint32LE(*_, patch_offset: usize, val: u32): !void { try _.checkPatchRange(patch_offset, 4); * = UINT32_LE.put(_.buffer, patch_offset, val); }
    pub fn patchUint32BE(*_, patch_offset: usize, val: u32): !void { try _.checkPatchRange(patch_offset, 4); * = UINT32_BE.put(_.buffer, patch_offset, val); }
    pub fn patchUint64BE(*_, patch_offset: usize, val: u64): !void { try _.checkPatchRange(patch_offset, 8); * = UINT64_BE.put(_.buffer, patch_offset, val); }
}
