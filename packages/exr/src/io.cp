// Binary input/output primitives, little-endian codecs, PeekRead, and Tracking streams.
// Ported from crates.io/exr@1.74.3 `src/io.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ExrError, u64ToUsize, usizeToU32, usizeToI32 } from "./error.cp";
import { F16 } from "./math.cp";

/// Returns `true` when the host CPU architecture is little-endian.
pub fn isNativeLittleEndian(): bool {
    return @import("builtin").cpu.arch.endian() == .little;
}

/// Binary reader over an in-memory byte slice with position tracking and single-byte peeking.
/// Combines upstream `PeekRead<Tracking<Cursor<&[u8]>>>` into a zero-allocation, seekable stream.
pub struct SliceReader {
    pub data: []const u8,
    pub pos: usize,

    /// Create a new `SliceReader` starting at byte offset 0.
    pub static fn init(data: []const u8): SliceReader {
        return SliceReader {
            data: data,
            pos: 0,
        };
    }

    /// Current byte position in the underlying buffer.
    pub fn bytePosition(): usize {
        return _.pos;
    }

    /// Total length of the underlying buffer in bytes.
    pub fn totalLen(): usize {
        return _.data.len;
    }

    /// Number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    /// Returns `true` when all bytes have been consumed.
    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    /// Remaining unread slice.
    pub fn remainingSlice(): []const u8 {
        if (_.pos >= _.data.len) return _.data[_.data.len..];
        return _.data[_.pos..];
    }

    /// Seek to an absolute byte position in the buffer.
    pub fn seekTo(*_, position: usize): void ! ExrError {
        if (position > _.data.len) return ExrError.UnexpectedEof;
        _.pos = position;
    }

    /// Skip `count` bytes forward without allocating.
    pub fn skipBytes(*_, count: usize): void ! ExrError {
        if (count > _.remaining()) return ExrError.UnexpectedEof;
        _.pos += count;
    }

    /// Peek at the next byte without advancing `pos`.
    pub fn peekU8(): u8 ! ExrError {
        if (_.pos >= _.data.len) return ExrError.UnexpectedEof;
        return _.data[_.pos];
    }

    /// If the next byte equals `expected`, advance past it and return `true`; otherwise return `false`.
    pub fn skipIfEq(*_, expected: u8): bool ! ExrError {
        if (_.pos >= _.data.len) return ExrError.UnexpectedEof;
        if (_.data[_.pos] == expected) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    /// Read a slice of exact length `count` without copying.
    pub fn readSlice(*_, count: usize): ([]const u8) ! ExrError {
        if (count > _.remaining()) return ExrError.UnexpectedEof;
        const start = _.pos;
        _.pos += count;
        return _.data[start .. start + count];
    }

    /// Copy exactly `dst.len` bytes into `dst`.
    pub fn readExact(*_, dst: []u8): void ! ExrError {
        if (dst.len > _.remaining()) return ExrError.UnexpectedEof;
        @memcpy(dst, _.data[_.pos .. _.pos + dst.len]);
        _.pos += dst.len;
    }

    /// Read a single `u8`.
    pub fn readU8(*_): u8 ! ExrError {
        if (_.pos >= _.data.len) return ExrError.UnexpectedEof;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Read a single `i8`.
    pub fn readI8(*_): i8 ! ExrError {
        const b = _.readU8() catch |e| return e;
        return @bitCast(b);
    }

    /// Read a little-endian `u16`.
    pub fn readU16Le(*_): u16 ! ExrError {
        const s = _.readSlice(2) catch |e| return e;
        return std.mem.readInt(u16, s[0..2], .little);
    }

    /// Read a little-endian `i16`.
    pub fn readI16Le(*_): i16 ! ExrError {
        const s = _.readSlice(2) catch |e| return e;
        return std.mem.readInt(i16, s[0..2], .little);
    }

    /// Read a little-endian `u32`.
    pub fn readU32Le(*_): u32 ! ExrError {
        const s = _.readSlice(4) catch |e| return e;
        return std.mem.readInt(u32, s[0..4], .little);
    }

    /// Read a little-endian `i32`.
    pub fn readI32Le(*_): i32 ! ExrError {
        const s = _.readSlice(4) catch |e| return e;
        return std.mem.readInt(i32, s[0..4], .little);
    }

    /// Read a little-endian `u64`.
    pub fn readU64Le(*_): u64 ! ExrError {
        const s = _.readSlice(8) catch |e| return e;
        return std.mem.readInt(u64, s[0..8], .little);
    }

    /// Read a little-endian `i64`.
    pub fn readI64Le(*_): i64 ! ExrError {
        const s = _.readSlice(8) catch |e| return e;
        return std.mem.readInt(i64, s[0..8], .little);
    }

    /// Read a little-endian IEEE 754 half-precision `F16`.
    pub fn readF16Le(*_): F16 ! ExrError {
        const bits = _.readU16Le() catch |e| return e;
        return F16.fromBits(bits);
    }

    /// Read a little-endian `f32`.
    pub fn readF32Le(*_): f32 ! ExrError {
        const bits = _.readU32Le() catch |e| return e;
        return @bitCast(bits);
    }

    /// Read a little-endian `f64`.
    pub fn readF64Le(*_): f64 ! ExrError {
        const bits = _.readU64Le() catch |e| return e;
        return @bitCast(bits);
    }

    /// Read a null-terminated byte string (up to `max_len` bytes, excluding the trailing NUL).
    /// Consumes the trailing `\0` byte.
    pub fn readNullTerminated(*_, max_len: usize): ([]const u8) ! ExrError {
        const start = _.pos;
        let len: usize = 0;
        while (_.pos < _.data.len) {
            const b = _.data[_.pos];
            _.pos += 1;
            if (b == 0) {
                return _.data[start .. start + len];
            }
            len += 1;
            if (len > max_len) return ExrError.Invalid;
        }
        return ExrError.UnexpectedEof;
    }

    /// Read `count` bytes into a newly allocated buffer.
    pub fn readAlloc(*_, allocator: std.mem.Allocator, count: usize): ([]u8) ! ExrError {
        const s = _.readSlice(count) catch |e| return e;
        const out = unsafe { allocator.alloc(u8, count) } catch return ExrError.OutOfMemory;
        @memcpy(out, s);
        return out;
    }

    /// Read `count` little-endian `u16` values into a newly allocated buffer.
    pub fn readU16SliceLe(*_, allocator: std.mem.Allocator, count: usize): ([]u16) ! ExrError {
        const byte_len = count * 2;
        if (byte_len > _.remaining()) return ExrError.UnexpectedEof;
        let out = unsafe { allocator.alloc(u16, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.readU16Le() catch {
                unsafe { allocator.free(out); }
                return ExrError.UnexpectedEof;
            };
        }
        return out;
    }

    /// Read `count` little-endian `u32` values into a newly allocated buffer.
    pub fn readU32SliceLe(*_, allocator: std.mem.Allocator, count: usize): ([]u32) ! ExrError {
        const byte_len = count * 4;
        if (byte_len > _.remaining()) return ExrError.UnexpectedEof;
        let out = unsafe { allocator.alloc(u32, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.readU32Le() catch {
                unsafe { allocator.free(out); }
                return ExrError.UnexpectedEof;
            };
        }
        return out;
    }

    /// Read `count` little-endian `u64` values into a newly allocated buffer.
    pub fn readU64SliceLe(*_, allocator: std.mem.Allocator, count: usize): ([]u64) ! ExrError {
        const byte_len = count * 8;
        if (byte_len > _.remaining()) return ExrError.UnexpectedEof;
        let out = unsafe { allocator.alloc(u64, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.readU64Le() catch {
                unsafe { allocator.free(out); }
                return ExrError.UnexpectedEof;
            };
        }
        return out;
    }

    /// Read `count` little-endian `f32` values into a newly allocated buffer.
    pub fn readF32SliceLe(*_, allocator: std.mem.Allocator, count: usize): ([]f32) ! ExrError {
        const byte_len = count * 4;
        if (byte_len > _.remaining()) return ExrError.UnexpectedEof;
        let out = unsafe { allocator.alloc(f32, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.readF32Le() catch {
                unsafe { allocator.free(out); }
                return ExrError.UnexpectedEof;
            };
        }
        return out;
    }

    /// Read `count` little-endian `F16` values into a newly allocated buffer.
    pub fn readF16SliceLe(*_, allocator: std.mem.Allocator, count: usize): ([]F16) ! ExrError {
        const byte_len = count * 2;
        if (byte_len > _.remaining()) return ExrError.UnexpectedEof;
        let out = unsafe { allocator.alloc(F16, count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            out[i] = _.readF16Le() catch {
                unsafe { allocator.free(out); }
                return ExrError.UnexpectedEof;
            };
        }
        return out;
    }
}

/// Growable binary writer with byte-position tracking and random-access patching
/// (used for writing OpenEXR offset tables after chunks are serialized).
pub struct BufferWriter {
    pub allocator: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8),
    pub pos: usize,

    pub static fn init(allocator: std.mem.Allocator): BufferWriter {
        return BufferWriter {
            allocator: allocator,
            buf: std.ArrayListUnmanaged(u8).empty,
            pos: 0,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, cap: usize): BufferWriter ! ExrError {
        let buf = OwnedBytes.init(allocator);
        buf.reserve(cap) catch return ExrError.OutOfMemory;
        return BufferWriter {
            allocator: allocator,
            buf: buf,
            pos: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
        _.pos = 0;
    }

    /// Detach and return the owned byte slice, resetting this writer.
    pub fn toOwnedSlice(*_): ([]u8) ! ExrError {
        const slice = _.buf.toOwnedSlice(_.allocator) catch return ExrError.OutOfMemory;
        _.pos = 0;
        return slice;
    }

    /// Borrow the currently written bytes.
    pub fn items(): []const u8 {
        return _.buf.items;
    }

    /// Current cursor position in bytes.
    pub fn bytePosition(): usize {
        return _.pos;
    }

    /// Total length written so far.
    pub fn len(): usize {
        return _.buf.items.len;
    }

    /// Seek the write cursor to `position` (must be `<= buf.items.len`).
    pub fn seekTo(*_, position: usize): void ! ExrError {
        if (position > _.buf.items.len) return ExrError.Invalid;
        _.pos = position;
    }

    /// Seek the write cursor back to the end of the buffer.
    pub fn seekToEnd(*_) {
        _.pos = _.buf.items.len;
    }

    /// Write raw bytes at the current position, extending the buffer if needed.
    pub fn writeSlice(*_, bytes: []const u8): void ! ExrError {
        if (bytes.len == 0) return;
        const end = _.pos + bytes.len;
        if (end > _.buf.items.len) {
            _.buf.resize(_.allocator, end) catch return ExrError.OutOfMemory;
        }
        @memcpy(_.buf.items[_.pos..end], bytes);
        _.pos = end;
    }

    /// Write a single `u8`.
    pub fn writeU8(*_, v: u8): void ! ExrError {
        const b: [1]u8 = [v];
        return _.writeSlice(&b);
    }

    /// Write a single `i8`.
    pub fn writeI8(*_, v: i8): void ! ExrError {
        return _.writeU8(@bitCast(v));
    }

    /// Write a little-endian `u16`.
    pub fn writeU16Le(*_, v: u16): void ! ExrError {
        let b: [2]u8 = [0, 0];
        std.mem.writeInt(u16, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `i16`.
    pub fn writeI16Le(*_, v: i16): void ! ExrError {
        let b: [2]u8 = [0, 0];
        std.mem.writeInt(i16, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `u32`.
    pub fn writeU32Le(*_, v: u32): void ! ExrError {
        let b: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(u32, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `i32`.
    pub fn writeI32Le(*_, v: i32): void ! ExrError {
        let b: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(i32, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `u64`.
    pub fn writeU64Le(*_, v: u64): void ! ExrError {
        let b: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `i64`.
    pub fn writeI64Le(*_, v: i64): void ! ExrError {
        let b: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(i64, &b, v, .little);
        return _.writeSlice(&b);
    }

    /// Write a little-endian `F16`.
    pub fn writeF16Le(*_, v: F16): void ! ExrError {
        return _.writeU16Le(v.bits);
    }

    /// Write a little-endian `f32`.
    pub fn writeF32Le(*_, v: f32): void ! ExrError {
        const bits: u32 = @bitCast(v);
        return _.writeU32Le(bits);
    }

    /// Write a little-endian `f64`.
    pub fn writeF64Le(*_, v: f64): void ! ExrError {
        const bits: u64 = @bitCast(v);
        return _.writeU64Le(bits);
    }

    /// Write a byte slice followed by a NUL (`0x00`) terminator.
    pub fn writeNullTerminated(*_, bytes: []const u8): void ! ExrError {
        _.writeSlice(bytes) catch |e| return e;
        return _.writeU8(0);
    }

    /// Write `count` zero bytes (useful for reserving offset table space).
    pub fn writeZeros(*_, count: usize): void ! ExrError {
        if (count == 0) return;
        const end = _.pos + count;
        if (end > _.buf.items.len) {
            _.buf.resize(_.allocator, end) catch return ExrError.OutOfMemory;
        }
        @memset(_.buf.items[_.pos..end], 0);
        _.pos = end;
    }

    /// Patch a little-endian `u64` at an arbitrary earlier `offset` without moving `pos`.
    pub fn patchU64LeAt(*_, offset: usize, v: u64): void ! ExrError {
        if (offset + 8 > _.buf.items.len) return ExrError.Invalid;
        std.mem.writeInt(u64, _.buf.items[offset .. offset + 8][0..8], v, .little);
    }

    /// Patch a little-endian `u32` at an arbitrary earlier `offset` without moving `pos`.
    pub fn patchU32LeAt(*_, offset: usize, v: u32): void ! ExrError {
        if (offset + 4 > _.buf.items.len) return ExrError.Invalid;
        std.mem.writeInt(u32, _.buf.items[offset .. offset + 4][0..4], v, .little);
    }

    /// Patch a little-endian `i32` at an arbitrary earlier `offset` without moving `pos`.
    pub fn patchI32LeAt(*_, offset: usize, v: i32): void ! ExrError {
        if (offset + 4 > _.buf.items.len) return ExrError.Invalid;
        std.mem.writeInt(i32, _.buf.items[offset .. offset + 4][0..4], v, .little);
    }

    /// Write a slice of `u16` in little-endian order.
    pub fn writeU16SliceLe(*_, values: []const u16): void ! ExrError {
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            _.writeU16Le(values[i]) catch |e| return e;
        }
    }

    /// Write a slice of `u32` in little-endian order.
    pub fn writeU32SliceLe(*_, values: []const u32): void ! ExrError {
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            _.writeU32Le(values[i]) catch |e| return e;
        }
    }

    /// Write a slice of `u64` in little-endian order.
    pub fn writeU64SliceLe(*_, values: []const u64): void ! ExrError {
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            _.writeU64Le(values[i]) catch |e| return e;
        }
    }

    /// Write a slice of `f32` in little-endian order.
    pub fn writeF32SliceLe(*_, values: []const f32): void ! ExrError {
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            _.writeF32Le(values[i]) catch |e| return e;
        }
    }

    /// Write a slice of `F16` in little-endian order.
    pub fn writeF16SliceLe(*_, values: []const F16): void ! ExrError {
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            _.writeF16Le(values[i]) catch |e| return e;
        }
    }
}

/// Peekable wrapper over a `SliceReader` matching upstream `PeekRead` API.
pub struct PeekRead {
    pub inner: SliceReader,
    pub peeked: u8?,

    pub static fn new(inner: SliceReader): PeekRead {
        return PeekRead {
            inner: inner,
            peeked: null,
        };
    }

    pub fn peekU8(*_): u8 ! ExrError {
        if (b := _.peeked) return b;
        const b = _.inner.readU8() catch |e| return e;
        _.peeked = b;
        return b;
    }

    pub fn skipIfEq(*_, expected: u8): bool ! ExrError {
        const b = _.peekU8() catch |e| return e;
        if (b == expected) {
            _.peeked = null;
            return true;
        }
        return false;
    }

    pub fn readU8(*_): u8 ! ExrError {
        if (b := _.peeked) {
            _.peeked = null;
            return b;
        }
        return _.inner.readU8();
    }

    pub fn bytePosition(): usize {
        if (_.peeked != null) {
            return _.inner.bytePosition() - 1;
        }
        return _.inner.bytePosition();
    }

    pub fn skipTo(*_, position: usize): void ! ExrError {
        _.inner.seekTo(position) catch |e| return e;
        _.peeked = null;
    }
}

/// Little-endian helper functions for standalone slices.
pub fn readU16Le(bytes: []const u8): u16 ! ExrError {
    if (bytes.len < 2) return ExrError.UnexpectedEof;
    return std.mem.readInt(u16, bytes[0..2], .little);
}

pub fn readI16Le(bytes: []const u8): i16 ! ExrError {
    if (bytes.len < 2) return ExrError.UnexpectedEof;
    return std.mem.readInt(i16, bytes[0..2], .little);
}

pub fn readU32Le(bytes: []const u8): u32 ! ExrError {
    if (bytes.len < 4) return ExrError.UnexpectedEof;
    return std.mem.readInt(u32, bytes[0..4], .little);
}

pub fn readI32Le(bytes: []const u8): i32 ! ExrError {
    if (bytes.len < 4) return ExrError.UnexpectedEof;
    return std.mem.readInt(i32, bytes[0..4], .little);
}

pub fn readU64Le(bytes: []const u8): u64 ! ExrError {
    if (bytes.len < 8) return ExrError.UnexpectedEof;
    return std.mem.readInt(u64, bytes[0..8], .little);
}

pub fn readF32Le(bytes: []const u8): f32 ! ExrError {
    const bits = readU32Le(bytes) catch |e| return e;
    return @bitCast(bits);
}

pub fn readF64Le(bytes: []const u8): f64 ! ExrError {
    const bits = readU64Le(bytes) catch |e| return e;
    return @bitCast(bits);
}

pub fn writeU16Le(dst: []u8, v: u16): void ! ExrError {
    if (dst.len < 2) return ExrError.Invalid;
    std.mem.writeInt(u16, dst[0..2], v, .little);
}

pub fn writeU32Le(dst: []u8, v: u32): void ! ExrError {
    if (dst.len < 4) return ExrError.Invalid;
    std.mem.writeInt(u32, dst[0..4], v, .little);
}

pub fn writeI32Le(dst: []u8, v: i32): void ! ExrError {
    if (dst.len < 4) return ExrError.Invalid;
    std.mem.writeInt(i32, dst[0..4], v, .little);
}

pub fn writeU64Le(dst: []u8, v: u64): void ! ExrError {
    if (dst.len < 8) return ExrError.Invalid;
    std.mem.writeInt(u64, dst[0..8], v, .little);
}

pub fn writeF32Le(dst: []u8, v: f32): void ! ExrError {
    return writeU32Le(dst, @bitCast(v));
}

pub fn writeF64Le(dst: []u8, v: f64): void ! ExrError {
    return writeU64Le(dst, @bitCast(v));
}

/// Convert a byte buffer of 16-bit elements in place between little-endian and native endianness.
pub fn swapEndianness16InPlace(bytes: []u8) {
    if (isNativeLittleEndian()) return;
    let i: usize = 0;
    while (i + 1 < bytes.len) : (i += 2) {
        const tmp = bytes[i];
        bytes[i] = bytes[i + 1];
        bytes[i + 1] = tmp;
    }
}

/// Convert a byte buffer of 32-bit elements in place between little-endian and native endianness.
pub fn swapEndianness32InPlace(bytes: []u8) {
    if (isNativeLittleEndian()) return;
    let i: usize = 0;
    while (i + 3 < bytes.len) : (i += 4) {
        const b0 = bytes[i];
        const b1 = bytes[i + 1];
        bytes[i] = bytes[i + 3];
        bytes[i + 1] = bytes[i + 2];
        bytes[i + 2] = b1;
        bytes[i + 3] = b0;
    }
}

/// Read an entire file from disk into a newly allocated byte slice.
pub fn readFileBytes(allocator: std.mem.Allocator, path: []const u8): ([]u8) ! ExrError {
    const file = std.fs.cwd().openFile(path, .{}) catch return ExrError.Io;
    defer file.close();
    const max_size: usize = 1024 * 1024 * 1024;
    return file.readToEndAlloc(allocator, max_size) catch return ExrError.Io;
}

/// Write an entire byte slice to a file on disk (creating or truncating it).
/// If writing fails, attempts to delete the partially written file.
pub fn writeFileBytes(path: []const u8, data: []const u8): void ! ExrError {
    const file = std.fs.cwd().createFile(path, .{}) catch return ExrError.Io;
    let ok: bool = false;
    defer {
        file.close();
        if (ok == false) {
            std.fs.cwd().deleteFile(path) catch {};
        }
    }
    file.writeAll(data) catch return ExrError.Io;
    ok = true;
}

/// Compute `usize` length from an `i32` byte-size field in an OpenEXR stream.
pub fn readByteLenI32(reader: *SliceReader): usize ! ExrError {
    const raw = reader.readI32Le() catch |e| return e;
    if (raw < 0) return ExrError.Invalid;
    return raw as usize;
}

/// Write a `usize` byte-size field as little-endian `i32`.
pub fn writeByteLenI32(writer: *BufferWriter, len: usize): void ! ExrError {
    const v = usizeToI32(len) catch return ExrError.IntegerOverflow;
    return writer.writeI32Le(v);
}

/// Write a `usize` byte-size field as little-endian `u32`.
pub fn writeByteLenU32(writer: *BufferWriter, len: usize): void ! ExrError {
    const v = usizeToU32(len) catch return ExrError.IntegerOverflow;
    return writer.writeU32Le(v);
}

/// Read a little-endian `u64` and convert to `usize`.
pub fn readOffsetU64(reader: *SliceReader): usize ! ExrError {
    const raw = reader.readU64Le() catch |e| return e;
    return u64ToUsize(raw);
}
