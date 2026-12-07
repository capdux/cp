// LZ77 compression and decompression engine for DEFLATE.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/lz77.rs` + `libflate_lz77`).

const std = @import("std");
import { FlateError, ReadResult } from "./error.cp";

/// Maximum backward distance in DEFLATE LZ77 pointers (32 KiB).
pub const MAX_DISTANCE: u16 = 32768;

/// Maximum sliding window size in bytes (32 KiB).
pub const MAX_WINDOW_SIZE: u16 = 32768;

/// Maximum match length of an LZ77 back-reference pointer (258 bytes).
pub const MAX_LENGTH: u16 = 258;

/// Minimum match length of an LZ77 back-reference pointer (3 bytes).
pub const MIN_LENGTH: u16 = 3;

const HASH_BITS: usize = 15;
const HASH_SIZE: usize = @as(usize, 1) << HASH_BITS;
const HASH_MASK: usize = HASH_SIZE - 1;
const MAX_CHAIN_STEPS: usize = 32;
const NO_POS: u32 = 0xFFFF_FFFF;

/// Compression level hint for LZ77 encoders (mapped into ZLIB/GZIP headers).
pub enum Lz77CompressionLevel {
    /// No compression (literals only).
    None,
    /// Fast compression.
    Fast,
    /// Balanced speed and compression ratio (default).
    Balance,
    /// Best compression ratio.
    Best,
}

/// An LZ77 code unit: either a literal byte or a `(length, backward_distance)` back-reference.
pub struct Lz77Code {
    is_pointer: bool;
    literal: u8;
    length: u16;
    backward_distance: u16;

    /// Constructs a literal byte code.
    pub static fn lit(b: u8): Lz77Code {
        return Lz77Code {
            is_pointer: false,
            literal: b,
            length: 0,
            backward_distance: 0,
        };
    }

    /// Constructs a back-reference pointer code.
    pub static fn ptr(length: u16, backward_distance: u16): Lz77Code {
        return Lz77Code {
            is_pointer: true,
            literal: 0,
            length: length,
            backward_distance: backward_distance,
        };
    }

    pub fn eql(other: Lz77Code): bool {
        if (_.is_pointer != other.is_pointer) return false;
        if (_.is_pointer) {
            return _.length == other.length && _.backward_distance == other.backward_distance;
        }
        return _.literal == other.literal;
    }
}

/// Strategy selector for `Lz77Encoder`.
pub enum Lz77EncoderMode {
    /// Hash-chain sliding-window LZ77 matcher (`DefaultLz77Encoder`).
    Default,
    /// Pass-through literal emitter (`NoCompressionLz77Encoder`).
    NoCompression,
}

/// Pure-CP LZ77 encoder supporting both `DefaultLz77Encoder` (hash-chain sliding window)
/// and `NoCompressionLz77Encoder` (literal-only pass-through).
pub struct Lz77Encoder {
    alloc: std.mem.Allocator;
    mode: Lz77EncoderMode;
    window_size: u16;
    level: Lz77CompressionLevel;
    history: std.ArrayListUnmanaged(u8);
    head: std.ArrayListUnmanaged(u32);
    prev: std.ArrayListUnmanaged(u32);

    /// Creates a `DefaultLz77Encoder` with the full 32 KiB window and balanced level.
    pub static fn defaultNew(alloc: std.mem.Allocator): Lz77Encoder {
        return Lz77Encoder.withWindowSize(alloc, MAX_WINDOW_SIZE);
    }

    /// Creates a `DefaultLz77Encoder` with a custom sliding window size (`256..=32768`).
    pub static fn withWindowSize(alloc: std.mem.Allocator, win_size: u16): Lz77Encoder {
        const clamped: u16 = if (win_size < 256) 256 else if (win_size > MAX_WINDOW_SIZE) MAX_WINDOW_SIZE else win_size;
        let head: std.ArrayListUnmanaged(u32) = .empty;
        head.resize(alloc, HASH_SIZE) catch @panic("libflate: out of memory");
        let i: usize = 0;
        while (i < HASH_SIZE) {
            head.items[i] = NO_POS;
            i += 1;
        }
        let prev: std.ArrayListUnmanaged(u32) = .empty;
        prev.resize(alloc, MAX_WINDOW_SIZE) catch @panic("libflate: out of memory");
        let j: usize = 0;
        while (j < MAX_WINDOW_SIZE) {
            prev.items[j] = NO_POS;
            j += 1;
        }
        return Lz77Encoder {
            alloc: alloc,
            mode: Lz77EncoderMode.Default,
            window_size: clamped,
            level: Lz77CompressionLevel.Balance,
            history: .empty,
            head: head,
            prev: prev,
        };
    }

    /// Creates a `NoCompressionLz77Encoder` that emits every input byte as a literal.
    pub static fn noCompressionNew(alloc: std.mem.Allocator): Lz77Encoder {
        return Lz77Encoder {
            alloc: alloc,
            mode: Lz77EncoderMode.NoCompression,
            window_size: MAX_WINDOW_SIZE,
            level: Lz77CompressionLevel.None,
            history: .empty,
            head: .empty,
            prev: .empty,
        };
    }

    pub fn deinit(*_) {
        _.history.deinit(_.alloc);
        _.head.deinit(_.alloc);
        _.prev.deinit(_.alloc);
    }

    pub fn windowSize(): u16 {
        return _.window_size;
    }

    pub fn compressionLevel(): Lz77CompressionLevel {
        return _.level;
    }

    static fn hash3(b0: u8, b1: u8, b2: u8): usize {
        const h: usize = (@as(usize, b0) << 10) ^ (@as(usize, b1) << 5) ^ @as(usize, b2);
        return h & HASH_MASK;
    }

    /// Encodes `buf` into LZ77 codes appended to `sink`.
    pub fn encode(*_, buf: []const u8, sink: *std.ArrayListUnmanaged(Lz77Code)) {
        if (@intFromEnum(_.mode) == @intFromEnum(Lz77EncoderMode.NoCompression)) {
            let i: usize = 0;
            while (i < buf.len) {
                sink.append(_.alloc, Lz77Code.lit(buf[i])) catch @panic("libflate: out of memory");
                i += 1;
            }
            return;
        }

        const start_pos = _.history.items.len;
        _.history.appendSlice(_.alloc, buf) catch @panic("libflate: out of memory");
        const data = _.history.items;
        const win: usize = @as(usize, _.window_size);

        let pos: usize = start_pos;
        while (pos < data.len) {
            let best_len: usize = 0;
            let best_dist: usize = 0;

            if (pos + 3 <= data.len) {
                const h = Lz77Encoder.hash3(data[pos], data[pos + 1], data[pos + 2]);
                let cand: u32 = _.head.items[h];
                let steps: usize = 0;
                const max_len: usize = if (data.len - pos < MAX_LENGTH) data.len - pos else MAX_LENGTH;

                while (cand != NO_POS && steps < MAX_CHAIN_STEPS) {
                    const cpos: usize = @as(usize, cand);
                    if (pos <= cpos) break;
                    const dist = pos - cpos;
                    if (dist > win) break;

                    if (data[cpos] == data[pos] && data[cpos + 1] == data[pos + 1] && data[cpos + 2] == data[pos + 2]) {
                        let mlen: usize = 3;
                        while (mlen < max_len && data[cpos + mlen] == data[pos + mlen]) {
                            mlen += 1;
                        }
                        if (mlen > best_len) {
                            best_len = mlen;
                            best_dist = dist;
                            if (best_len >= max_len) break;
                        }
                    }
                    cand = _.prev.items[cpos & (MAX_WINDOW_SIZE - 1)];
                    steps += 1;
                }

                // Insert current position into hash chain
                _.prev.items[pos & (MAX_WINDOW_SIZE - 1)] = _.head.items[h];
                _.head.items[h] = @as(u32, @intCast(pos));
            }

            if (best_len >= MIN_LENGTH) {
                sink.append(_.alloc, Lz77Code.ptr(@as(u16, @intCast(best_len)), @as(u16, @intCast(best_dist)))) catch @panic("libflate: out of memory");
                // Index intermediate positions in the matched span
                let skip: usize = 1;
                while (skip < best_len) {
                    const p = pos + skip;
                    if (p + 3 <= data.len) {
                        const h2 = Lz77Encoder.hash3(data[p], data[p + 1], data[p + 2]);
                        _.prev.items[p & (MAX_WINDOW_SIZE - 1)] = _.head.items[h2];
                        _.head.items[h2] = @as(u32, @intCast(p));
                    }
                    skip += 1;
                }
                pos += best_len;
            } else {
                sink.append(_.alloc, Lz77Code.lit(data[pos])) catch @panic("libflate: out of memory");
                pos += 1;
            }
        }
    }

    /// Flushes any pending encoder state into `sink`.
    pub fn flush(*_, sink: *std.ArrayListUnmanaged(Lz77Code)) {
        * = _;
        * = sink;
    }
}

/// Sliding-window LZ77 decoder maintaining up to 32 KiB of decoded history plus unread output.
pub struct Lz77Decoder {
    alloc: std.mem.Allocator;
    /// Decoded byte history (unread bytes begin at `read_offset`).
    buf: std.ArrayListUnmanaged(u8);
    /// Offset of the first unread byte in `buf`.
    read_offset: usize;

    pub static fn new(alloc: std.mem.Allocator): Lz77Decoder {
        return Lz77Decoder {
            alloc: alloc,
            buf: .empty,
            read_offset: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Clears all buffered history and unread bytes.
    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.read_offset = 0;
    }

    /// Returns the slice of decoded-but-unread bytes.
    pub fn buffer(): []const u8 {
        if (_.read_offset >= _.buf.items.len) return "";
        return _.buf.items[_.read_offset.._.buf.items.len];
    }

    /// Appends raw uncompressed bytes directly to the decoded buffer.
    pub fn extendFromSlice(*_, slice: []const u8) {
        _.buf.appendSlice(_.alloc, slice) catch @panic("libflate: out of memory");
    }

    /// Decodes a single `Lz77Code` (literal or back-reference pointer).
    pub fn decode(*_, code: Lz77Code): FlateError {
        if (!code.is_pointer) {
            _.buf.append(_.alloc, code.literal) catch return FlateError.outOfMemory();
            return FlateError.ok();
        }
        const dist: usize = @as(usize, code.backward_distance);
        const length: usize = @as(usize, code.length);
        if (dist == 0 || dist > _.buf.items.len) {
            return FlateError.invalidData("LZ77 backward distance exceeds decoded history");
        }
        let i: usize = 0;
        while (i < length) {
            const src_idx = _.buf.items.len - dist;
            const b = _.buf.items[src_idx];
            _.buf.append(_.alloc, b) catch return FlateError.outOfMemory();
            i += 1;
        }
        return FlateError.ok();
    }

    /// Copies up to `out.len` unread decoded bytes into `out` and compacts history beyond 32 KiB.
    pub fn read(*_, out: []u8): ReadResult {
        const avail = _.buf.items.len - _.read_offset;
        if (avail == 0 || out.len == 0) return ReadResult.ok(0);
        const take: usize = if (out.len < avail) out.len else avail;
        let i: usize = 0;
        while (i < take) {
            out[i] = _.buf.items[_.read_offset + i];
            i += 1;
        }
        _.read_offset += take;

        // Compact old history once consumed prefix exceeds 2 * MAX_WINDOW_SIZE
        const compact_threshold: usize = @as(usize, MAX_WINDOW_SIZE) * 2;
        if (_.read_offset >= compact_threshold) {
            const drop = _.read_offset - @as(usize, MAX_WINDOW_SIZE);
            const keep = _.buf.items.len - drop;
            let k: usize = 0;
            while (k < keep) {
                _.buf.items[k] = _.buf.items[drop + k];
                k += 1;
            }
            _.buf.items.len = keep;
            _.read_offset -= drop;
        }
        return ReadResult.ok(take);
    }
}
