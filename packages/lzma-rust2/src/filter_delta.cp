// lzma-rust2/src/filter_delta.cp
// Delta filter coder, streaming reader, and streaming writer
// matching crates.io/lzma-rust2@0.26.0 (src/filter/delta.rs).

const std = @import("std");
import { LzmaErrorSet } from "./error.cp";

/// Minimum allowed delta distance in bytes (1 byte).
pub const DELTA_MIN_DISTANCE: usize = 1;

/// Maximum allowed delta distance in bytes (256 bytes).
pub const DELTA_MAX_DISTANCE: usize = 256;

/// Bitmask for indexing the 256-byte circular history buffer.
pub const DELTA_DISTANCE_MASK: usize = DELTA_MAX_DISTANCE - 1;

/// Default internal scratch buffer size for streaming delta writers.
pub const DELTA_DEFAULT_BUF_SIZE: usize = 4096;

/// XZ filter identifier for the Delta filter (`0x03`).
pub const XZ_FILTER_ID_DELTA: u64 = 0x03;

/// Validates that `distance` is in the legal range `1..=256`.
pub fn validateDeltaDistance(distance: usize): !usize {
    if (distance < DELTA_MIN_DISTANCE or distance > DELTA_MAX_DISTANCE) {
        return LzmaErrorSet.InvalidInput;
    }
    return distance;
}

/// Encodes a delta distance (`1..=256`) into its 1-byte XZ/7z property (`0..=255`).
pub fn encodeDeltaProperty(distance: usize): !u8 {
    * = try validateDeltaDistance(distance);
    return @intCast(distance - 1);
}

/// Decodes a 1-byte XZ/7z delta property (`0..=255`) into a distance (`1..=256`).
pub fn decodeDeltaProperty(prop: u8): usize {
    return (prop as usize) + 1;
}

/// Stateful byte-wise Delta filter (`lzma_rust2::filter::delta::Delta`).
///
/// Maintains a 256-byte circular history ring buffer and a wrapping `u8` cursor
/// so that encoding and decoding are exact inverses across arbitrary chunk boundaries:
/// - Encode: `out[i] = in[i] -% history[(pos + distance) & 255]`, `history[pos] = in[i]`, `pos -%= 1`
/// - Decode: `out[i] = in[i] +% history[(pos + distance) & 255]`, `history[pos] = out[i]`, `pos -%= 1`
pub struct DeltaCoder {
    pub distance: usize,
    pub history: [256]u8,
    pub pos: u8,
    pub bytes_processed: u64,

    /// Initializes a new `DeltaCoder` with the given `distance` (`1..=256`).
    pub static fn init(distance: usize): !DeltaCoder {
        const valid_dist = try validateDeltaDistance(distance);
        return DeltaCoder {
            distance: valid_dist,
            history: [0; 256],
            pos: 0,
            bytes_processed: 0,
        };
    }

    /// Initializes a `DeltaCoder` from an XZ/7z 1-byte property (`0..=255`).
    pub static fn fromProperty(prop: u8): DeltaCoder {
        return DeltaCoder {
            distance: decodeDeltaProperty(prop),
            history: [0; 256],
            pos: 0,
            bytes_processed: 0,
        };
    }

    /// Initializes a `DeltaCoder` with a clamped distance (for infallible contexts).
    pub static fn initClamped(distance: usize): DeltaCoder {
        let d = distance;
        if (d < DELTA_MIN_DISTANCE) {
            d = DELTA_MIN_DISTANCE;
        } else if (d > DELTA_MAX_DISTANCE) {
            d = DELTA_MAX_DISTANCE;
        }
        return DeltaCoder {
            distance: d,
            history: [0; 256],
            pos: 0,
            bytes_processed: 0,
        };
    }

    /// Resets the history buffer, cursor position, and processed byte counter.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < DELTA_MAX_DISTANCE) {
            _.history[i] = 0;
            i += 1;
        }
        _.pos = 0;
        _.bytes_processed = 0;
    }

    /// Returns the configured delta distance (`1..=256`).
    pub fn getDistance(): usize {
        return _.distance;
    }

    /// Returns the 1-byte XZ/7z property corresponding to this coder's distance.
    pub fn propertyByte(): u8 {
        return @intCast(_.distance - 1);
    }

    /// Returns the total number of bytes encoded or decoded so far.
    pub fn totalBytes(): u64 {
        return _.bytes_processed;
    }

    /// Encodes a single byte and advances the circular history state.
    pub fn encodeByte(*_, original: u8): u8 {
        const cur_pos: usize = _.pos as usize;
        const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
        const encoded: u8 = original -% h;
        _.history[cur_pos & DELTA_DISTANCE_MASK] = original;
        _.pos = _.pos -% 1;
        _.bytes_processed += 1;
        return encoded;
    }

    /// Decodes a single byte and advances the circular history state.
    pub fn decodeByte(*_, delta_byte: u8): u8 {
        const cur_pos: usize = _.pos as usize;
        const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
        const decoded: u8 = delta_byte +% h;
        _.history[cur_pos & DELTA_DISTANCE_MASK] = decoded;
        _.pos = _.pos -% 1;
        _.bytes_processed += 1;
        return decoded;
    }

    /// Encodes `buf` in place using the delta filter.
    pub fn encodeInPlace(*_, buf: []u8) {
        let i: usize = 0;
        while (i < buf.len) {
            const cur_pos: usize = _.pos as usize;
            const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
            const original: u8 = buf[i];
            buf[i] = original -% h;
            _.history[cur_pos & DELTA_DISTANCE_MASK] = original;
            _.pos = _.pos -% 1;
            i += 1;
        }
        _.bytes_processed += buf.len as u64;
    }

    /// Decodes `buf` in place using the inverse delta filter.
    pub fn decodeInPlace(*_, buf: []u8) {
        let i: usize = 0;
        while (i < buf.len) {
            const cur_pos: usize = _.pos as usize;
            const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
            const decoded: u8 = buf[i] +% h;
            buf[i] = decoded;
            _.history[cur_pos & DELTA_DISTANCE_MASK] = decoded;
            _.pos = _.pos -% 1;
            i += 1;
        }
        _.bytes_processed += buf.len as u64;
    }

    /// Encodes `src` into `dst`. Returns `BufferTooSmall` if `dst.len < src.len`.
    pub fn encodeSlice(*_, src: []const u8, dst: []u8): !usize {
        if (dst.len < src.len) {
            return LzmaErrorSet.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < src.len) {
            const cur_pos: usize = _.pos as usize;
            const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
            const original: u8 = src[i];
            dst[i] = original -% h;
            _.history[cur_pos & DELTA_DISTANCE_MASK] = original;
            _.pos = _.pos -% 1;
            i += 1;
        }
        _.bytes_processed += src.len as u64;
        return src.len;
    }

    /// Decodes `src` into `dst`. Returns `BufferTooSmall` if `dst.len < src.len`.
    pub fn decodeSlice(*_, src: []const u8, dst: []u8): !usize {
        if (dst.len < src.len) {
            return LzmaErrorSet.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < src.len) {
            const cur_pos: usize = _.pos as usize;
            const h: u8 = _.history[(_.distance +% cur_pos) & DELTA_DISTANCE_MASK];
            const decoded: u8 = src[i] +% h;
            dst[i] = decoded;
            _.history[cur_pos & DELTA_DISTANCE_MASK] = decoded;
            _.pos = _.pos -% 1;
            i += 1;
        }
        _.bytes_processed += src.len as u64;
        return src.len;
    }

    /// Allocates and returns a delta-encoded copy of `src`. Caller owns the returned slice.
    pub fn encodeAlloc(*_, allocator: std.mem.Allocator, src: []const u8): ![]u8 {
        const out = try unsafe { allocator.alloc(u8, src.len) };
        errdefer { unsafe { allocator.free(out); } }
        * = try _.encodeSlice(src, out);
        return out;
    }

    /// Allocates and returns a delta-decoded copy of `src`. Caller owns the returned slice.
    pub fn decodeAlloc(*_, allocator: std.mem.Allocator, src: []const u8): ![]u8 {
        const out = try unsafe { allocator.alloc(u8, src.len) };
        errdefer { unsafe { allocator.free(out); } }
        * = try _.decodeSlice(src, out);
        return out;
    }
}

/// Slice-backed streaming reader that applies delta decoding on each read
/// (`lzma_rust2::filter::delta::DeltaReader`).
pub struct DeltaReader {
    pub input: []const u8,
    pub offset: usize,
    pub delta: DeltaCoder,

    /// Creates a new `DeltaReader` over `input` with the given `distance` (`1..=256`).
    pub static fn init(input: []const u8, distance: usize): !DeltaReader {
        const coder = try DeltaCoder.init(distance);
        return DeltaReader {
            input: input,
            offset: 0,
            delta: coder,
        };
    }

    /// Creates a new `DeltaReader` from an XZ/7z property byte (`0..=255`).
    pub static fn fromProperty(input: []const u8, prop: u8): DeltaReader {
        return DeltaReader {
            input: input,
            offset: 0,
            delta: DeltaCoder.fromProperty(prop),
        };
    }

    /// Resets the reader to the start of `new_input` and clears the delta history.
    pub fn reset(*_, new_input: []const u8) {
        _.input = new_input;
        _.offset = 0;
        _.delta.reset();
    }

    /// Rewinds the reader back to offset 0 on the current input slice and clears history.
    pub fn rewind(*_) {
        _.offset = 0;
        _.delta.reset();
    }

    /// Returns the number of unread bytes remaining in the input slice.
    pub fn remaining(): usize {
        if (_.offset >= _.input.len) return 0;
        return _.input.len - _.offset;
    }

    /// Returns true if all input bytes have been consumed.
    pub fn isEof(): bool {
        return _.offset >= _.input.len;
    }

    /// Returns the total number of bytes read and decoded so far.
    pub fn bytesRead(): usize {
        return _.offset;
    }

    /// Returns the underlying unread input slice.
    pub fn unreadSlice(): []const u8 {
        if (_.offset >= _.input.len) return _.input[_.input.len..];
        return _.input[_.offset..];
    }

    /// Reads up to `buf.len` bytes, applying delta decoding in place.
    /// Returns the number of bytes written to `buf` (0 at EOF).
    pub fn read(*_, buf: []u8): usize {
        if (buf.len == 0 or _.offset >= _.input.len) {
            return 0;
        }
        const avail = _.input.len - _.offset;
        const n = if (buf.len < avail) buf.len else avail;
        @memcpy(buf[0..n], _.input[_.offset..(_.offset + n)]);
        _.offset += n;
        _.delta.decodeInPlace(buf[0..n]);
        return n;
    }

    /// Reads exactly `buf.len` decoded bytes, returning `UnexpectedEof` if fewer remain.
    pub fn readExact(*_, buf: []u8): !void {
        if (_.remaining() < buf.len) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const n = _.read(buf);
        if (n != buf.len) {
            return LzmaErrorSet.UnexpectedEof;
        }
    }

    /// Reads and decodes all remaining bytes into a freshly allocated slice.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const rem = _.remaining();
        const out = try unsafe { allocator.alloc(u8, rem) };
        errdefer { unsafe { allocator.free(out); } }
        if (rem > 0) {
            * = _.read(out);
        }
        return out;
    }
}

/// Growable-buffer streaming writer that applies delta encoding on each write
/// (`lzma_rust2::filter::delta::DeltaWriter`).
pub struct DeltaWriter {
    pub allocator: std.mem.Allocator,
    pub delta: DeltaCoder,
    pub out: std.ArrayList(u8),
    pub scratch: std.ArrayList(u8),
    pub bytes_written: u64,
    pub flushed: bool,

    /// Creates a new `DeltaWriter` with the given `distance` (`1..=256`).
    pub static fn init(allocator: std.mem.Allocator, distance: usize): !DeltaWriter {
        const coder = try DeltaCoder.init(distance);
        return DeltaWriter {
            allocator: allocator,
            delta: coder,
            out: .empty,
            scratch: .empty,
            bytes_written: 0,
            flushed: false,
        };
    }

    /// Creates a new `DeltaWriter` from an XZ/7z property byte (`0..=255`).
    pub static fn fromProperty(allocator: std.mem.Allocator, prop: u8): DeltaWriter {
        return DeltaWriter {
            allocator: allocator,
            delta: DeltaCoder.fromProperty(prop),
            out: .empty,
            scratch: .empty,
            bytes_written: 0,
            flushed: false,
        };
    }

    /// Frees internal output and scratch buffers.
    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
        _.scratch.deinit(_.allocator);
    }

    /// Resets the encoder state and clears buffered output while retaining capacity.
    pub fn reset(*_) {
        _.delta.reset();
        _.out.clearRetainingCapacity();
        _.scratch.clearRetainingCapacity();
        _.bytes_written = 0;
        _.flushed = false;
    }

    /// Encodes `buf` and appends the delta-filtered bytes to the output buffer.
    /// Returns the number of bytes accepted (`buf.len`).
    pub fn write(*_, buf: []const u8): !usize {
        if (buf.len == 0) return 0;
        if (_.scratch.items.len < buf.len) {
            try _.scratch.resize(_.allocator, buf.len);
        }
        @memcpy(_.scratch.items[0..buf.len], buf);
        _.delta.encodeInPlace(_.scratch.items[0..buf.len]);
        try _.out.appendSlice(_.allocator, _.scratch.items[0..buf.len]);
        _.bytes_written += buf.len as u64;
        _.flushed = false;
        return buf.len;
    }

    /// Encodes and writes all bytes in `buf`.
    pub fn writeAll(*_, buf: []const u8): !void {
        * = try _.write(buf);
    }

    /// Encodes and writes a single byte.
    pub fn writeByte(*_, b: u8): !void {
        const enc_b = _.delta.encodeByte(b);
        try _.out.append(_.allocator, enc_b);
        _.bytes_written += 1;
        _.flushed = false;
    }

    /// Marks the writer as flushed (Delta has no lookahead tail bytes).
    pub fn flush(*_): !void {
        _.flushed = true;
    }

    /// Returns a read-only view of the delta-encoded bytes produced so far.
    pub fn bytes(): []const u8 {
        return _.out.items;
    }

    /// Returns the number of input bytes written so far.
    pub fn totalWritten(): u64 {
        return _.bytes_written;
    }

    /// Transfers ownership of the encoded byte buffer to the caller and resets the writer.
    pub fn toOwnedSlice(*_): ![]u8 {
        _.flushed = true;
        return try _.out.toOwnedSlice(_.allocator);
    }
}

/// One-shot in-place delta encoding with `distance` (`1..=256`).
pub fn deltaEncodeInPlace(buf: []u8, distance: usize): !void {
    let coder = try DeltaCoder.init(distance);
    coder.encodeInPlace(buf);
}

/// One-shot in-place delta decoding with `distance` (`1..=256`).
pub fn deltaDecodeInPlace(buf: []u8, distance: usize): !void {
    let coder = try DeltaCoder.init(distance);
    coder.decodeInPlace(buf);
}

/// One-shot allocating delta encoding with `distance` (`1..=256`).
pub fn deltaEncodeAlloc(allocator: std.mem.Allocator, src: []const u8, distance: usize): ![]u8 {
    let coder = try DeltaCoder.init(distance);
    return try coder.encodeAlloc(allocator, src);
}

/// One-shot allocating delta decoding with `distance` (`1..=256`).
pub fn deltaDecodeAlloc(allocator: std.mem.Allocator, src: []const u8, distance: usize): ![]u8 {
    let coder = try DeltaCoder.init(distance);
    return try coder.decodeAlloc(allocator, src);
}

/// Computes a fast delta-encoded preview metric: counts zero bytes produced
/// at a candidate `distance`, useful for heuristic distance selection.
pub fn deltaZeroScore(src: []const u8, distance: usize): !usize {
    const d = try validateDeltaDistance(distance);
    let coder = try DeltaCoder.init(d);
    let zeros: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (coder.encodeByte(src[i]) == 0) {
            zeros += 1;
        }
        i += 1;
    }
    return zeros;
}

/// Selects the best delta distance among `candidates` by maximizing zero-byte output.
pub fn selectBestDeltaDistance(src: []const u8, candidates: []const usize): !usize {
    if (candidates.len == 0) {
        return LzmaErrorSet.InvalidInput;
    }
    let best_dist: usize = try validateDeltaDistance(candidates[0]);
    let best_score: usize = try deltaZeroScore(src, best_dist);
    let i: usize = 1;
    while (i < candidates.len) {
        const dist = try validateDeltaDistance(candidates[i]);
        const score = try deltaZeroScore(src, dist);
        if (score > best_score) {
            best_score = score;
            best_dist = dist;
        }
        i += 1;
    }
    return best_dist;
}

export {
    DELTA_MIN_DISTANCE,
    DELTA_MAX_DISTANCE,
    DELTA_DISTANCE_MASK,
    DELTA_DEFAULT_BUF_SIZE,
    XZ_FILTER_ID_DELTA,
    validateDeltaDistance,
    encodeDeltaProperty,
    decodeDeltaProperty,
    DeltaCoder,
    DeltaReader,
    DeltaWriter,
    deltaEncodeInPlace,
    deltaDecodeInPlace,
    deltaEncodeAlloc,
    deltaDecodeAlloc,
    deltaZeroScore,
    selectBestDeltaDistance,
};
