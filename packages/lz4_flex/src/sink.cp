// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Output sink abstractions for LZ4 compression and decompression (1:1 port of Rust `lz4_flex::sink`).
///
/// Provides the `Sink` trait, `SliceSink` (backed by a caller-provided mutable byte slice),
/// and `VecSink` / `PtrSink` (backed by a dynamically grown `std.ArrayListUnmanaged(u8)` buffer).

import { sliceCopy, copyWithin, copyWithinOverlapping, fillBytes } from "./fastcpy.cp";

/// Compile-time feature flag mirroring Cargo `alloc`.
pub const FEATURE_ALLOC: bool = true;

/// Compile-time feature flag mirroring Cargo `frame`.
pub const FEATURE_FRAME: bool = true;

/// Output sink trait used by the LZ4 block compressor and decompressor.
///
/// Mirrors `lz4_flex::sink::Sink`.
pub trait Sink {
    /// Reads the byte at `idx` in the already-written prefix of the sink.
    fn byteAt(*_, idx: usize): u8;

    /// Pushes a single byte to the end of the sink and advances `pos` by 1.
    fn push(*_, byte: u8);

    /// Returns the current write cursor position in bytes.
    fn pos(): usize;

    /// Returns the total writable capacity of the sink in bytes.
    fn capacity(): usize;

    /// Sets the write cursor position directly.
    fn setPos(*_, new_pos: usize);

    /// Appends `len` copies of `byte` to the sink (fast path for RLE offset == 1).
    fn extendWithFill(*_, byte: u8, len: usize);

    /// Extends the sink with all bytes of `data`.
    fn extendFromSlice(*_, data: []const u8);

    /// Copies `data.len` bytes into the sink (wild copy) and advances `pos` by `copy_len`.
    fn extendFromSliceWild(*_, data: []const u8, copy_len: usize);

    /// Copies `wild_len` bytes starting at `start` to the end of the sink, advancing `pos` by `copy_len`.
    fn extendFromWithin(*_, start: usize, wild_len: usize, copy_len: usize);

    /// Copies `num_bytes` starting at `start` to the end of the sink with overlapping RLE semantics.
    fn extendFromWithinOverlapping(*_, start: usize, num_bytes: usize);
}

/// `SliceSink` is used as a target to compress or decompress data into a preallocated mutable byte slice.
///
/// # Handling of Capacity
/// Extend methods panic if there is insufficient capacity left in the sink.
///
/// # Invariants
/// - Bytes `[0..pos()]` are always initialized.
///
/// Mirrors `lz4_flex::sink::SliceSink`.
@[Debug]
pub struct SliceSink {
    /// The working destination byte slice.
    pub output: []u8,
    /// Number of bytes at the start of `output` currently written.
    pub cursor: usize,

    /// Creates a `SliceSink` backed by the given byte slice starting at `init_pos`.
    /// Panics if `init_pos > output.len`.
    pub static fn init(output: []u8, init_pos: usize): SliceSink {
        if (init_pos > output.len) {
            @panic("SliceSink: initial pos exceeds output slice length");
        }
        return SliceSink{
            output: output,
            cursor: init_pos,
        };
    }

    /// Returns a read-only view of the written bytes `[0..cursor]`.
    pub fn written(): []const u8 {
        return _.output[0.._.cursor];
    }

    /// Returns the remaining writable capacity in bytes.
    pub fn remaining(): usize {
        return _.output.len - _.cursor;
    }

    /// Returns a slice of the underlying buffer from `start` to `end`.
    pub fn sliceRange(start: usize, end: usize): []const u8 {
        if (end > _.output.len || start > end) {
            @panic("SliceSink: sliceRange out of bounds");
        }
        return _.output[start..end];
    }

    /// Returns a raw mutable byte slice of the entire backing buffer.
    pub fn asMutSlice(*_): []u8 {
        return _.output;
    }
}

impl Sink for SliceSink {
    fn byteAt(*_, idx: usize): u8 {
        return _.output[idx];
    }

    fn push(*_, byte: u8) {
        _.output[_.cursor] = byte;
        _.cursor += 1;
    }

    fn pos(): usize {
        return _.cursor;
    }

    fn capacity(): usize {
        return _.output.len;
    }

    fn setPos(*_, new_pos: usize) {
        if (new_pos > _.output.len) {
            @panic("SliceSink: new_pos exceeds capacity");
        }
        _.cursor = new_pos;
    }

    fn extendWithFill(*_, byte: u8, len: usize) {
        fillBytes(_.output, _.cursor, len, byte);
        _.cursor += len;
    }

    fn extendFromSlice(*_, data: []const u8) {
        _.extendFromSliceWild(data, data.len);
    }

    fn extendFromSliceWild(*_, data: []const u8, copy_len: usize) {
        if (copy_len > data.len) {
            @panic("SliceSink: copy_len exceeds data.len");
        }
        sliceCopy(data, _.output[_.cursor..(_.cursor + data.len)]);
        _.cursor += copy_len;
    }

    fn extendFromWithin(*_, start: usize, wild_len: usize, copy_len: usize) {
        copyWithin(_.output, start, _.cursor, wild_len);
        _.cursor += copy_len;
    }

    fn extendFromWithinOverlapping(*_, start: usize, num_bytes: usize) {
        copyWithinOverlapping(_.output, start, _.cursor, num_bytes);
        _.cursor += num_bytes;
    }
}

/// Pointer-backed sink mirroring `lz4_flex::sink::PtrSink`.
///
/// Wraps a preallocated mutable byte slice with explicit tracked `cursor` and `cap`,
/// supporting fast wild-copy operations for unchecked/allocator-backed paths.
@cfg(FEATURE_ALLOC)
@[Debug]
pub struct PtrSink {
    /// Backing mutable byte buffer.
    pub output: []u8,
    /// Current write position within `output`.
    pub cursor: usize,
    /// Logical capacity limit within `output`.
    pub cap: usize,

    /// Creates a `PtrSink` backed by a preallocated mutable buffer starting at `init_pos`.
    pub static fn init(output: []u8, init_pos: usize): PtrSink {
        if (init_pos > output.len) {
            @panic("PtrSink: invalid pos for buffer length");
        }
        return PtrSink{
            output: output,
            cursor: init_pos,
            cap: output.len,
        };
    }

    /// Creates a `PtrSink` backed by a `std.ArrayListUnmanaged(u8)` whose length is already
    /// reserved/resized to at least `init_pos`.
    pub static fn fromList(list: *std.ArrayListUnmanaged(u8), init_pos: usize): PtrSink {
        if (init_pos > list.items.len) {
            @panic("PtrSink: invalid pos for list length");
        }
        return PtrSink{
            output: list.items,
            cursor: init_pos,
            cap: list.items.len,
        };
    }

    /// Returns a read-only slice of the written portion `[0..cursor]`.
    pub fn written(): []const u8 {
        return _.output[0.._.cursor];
    }
}

@cfg(FEATURE_ALLOC)
impl Sink for PtrSink {
    fn byteAt(*_, idx: usize): u8 {
        return _.output[idx];
    }

    fn push(*_, byte: u8) {
        _.output[_.cursor] = byte;
        _.cursor += 1;
    }

    fn pos(): usize {
        return _.cursor;
    }

    fn capacity(): usize {
        return _.cap;
    }

    fn setPos(*_, new_pos: usize) {
        if (new_pos > _.cap) {
            @panic("PtrSink: new_pos exceeds capacity");
        }
        _.cursor = new_pos;
    }

    fn extendWithFill(*_, byte: u8, len: usize) {
        fillBytes(_.output, _.cursor, len, byte);
        _.cursor += len;
    }

    fn extendFromSlice(*_, data: []const u8) {
        _.extendFromSliceWild(data, data.len);
    }

    fn extendFromSliceWild(*_, data: []const u8, copy_len: usize) {
        if (copy_len > data.len) {
            @panic("PtrSink: copy_len exceeds data.len");
        }
        if (copy_len > 0) {
            @memcpy(_.output[_.cursor..(_.cursor + copy_len)], data[0..copy_len]);
        }
        _.cursor += copy_len;
    }

    fn extendFromWithin(*_, start: usize, wild_len: usize, copy_len: usize) {
        copyWithin(_.output, start, _.cursor, wild_len);
        _.cursor += copy_len;
    }

    fn extendFromWithinOverlapping(*_, start: usize, num_bytes: usize) {
        copyWithinOverlapping(_.output, start, _.cursor, num_bytes);
        _.cursor += num_bytes;
    }
}

/// Resizes `vec` to `offset + required_capacity` (zero-filling any newly grown bytes) and
/// returns a `SliceSink` targeting `vec.items[offset..]` with initial write position `pos`.
///
/// Mirrors `lz4_flex::sink::vec_sink_for_compression`.
@cfg(FEATURE_FRAME)
pub fn vecSinkForCompression(
    allocator: std.mem.Allocator,
    vec: *std.ArrayListUnmanaged(u8),
    offset: usize,
    pos: usize,
    required_capacity: usize,
): SliceSink {
    const target_len = offset + required_capacity;
    if (vec.items.len < target_len) {
        const old_len = vec.items.len;
        vec.resize(allocator, target_len) catch @panic("vecSinkForCompression: out of memory");
        if (target_len > old_len) {
            @memset(vec.items[old_len..target_len], 0);
        }
    } else if (vec.items.len > target_len) {
        vec.items.len = target_len;
    }
    return SliceSink.init(vec.items[offset..target_len], pos);
}

/// Resizes `vec` to `offset + required_capacity` (zero-filling any newly grown bytes) and
/// returns a `SliceSink` targeting `vec.items[offset..]` with initial write position `pos`.
///
/// Mirrors `lz4_flex::sink::vec_sink_for_decompression`.
@cfg(FEATURE_FRAME)
pub fn vecSinkForDecompression(
    allocator: std.mem.Allocator,
    vec: *std.ArrayListUnmanaged(u8),
    offset: usize,
    pos: usize,
    required_capacity: usize,
): SliceSink {
    const target_len = offset + required_capacity;
    if (vec.items.len < target_len) {
        const old_len = vec.items.len;
        vec.resize(allocator, target_len) catch @panic("vecSinkForDecompression: out of memory");
        if (target_len > old_len) {
            @memset(vec.items[old_len..target_len], 0);
        }
    } else if (vec.items.len > target_len) {
        vec.items.len = target_len;
    }
    return SliceSink.init(vec.items[offset..target_len], pos);
}
