// lzma-rust2/src/filter_bcj2.cp
// BCJ2 (Branch/Call/Jump v2) 4-stream x86 executable filter
// matching crates.io/lzma-rust2@0.26.0 (src/filter/bcj2.rs, decode.rs, encode.rs).

const std = @import("std");
import { readU32LE, readU32BE, writeU32LE, writeU32BE } from "cap:bin";
import { LzmaErrorSet } from "./error.cp";

/// Number of raw streams produced and consumed by BCJ2 (MAIN, CALL, JUMP, RC).
pub const BCJ2_NUM_STREAMS: usize = 4;

/// Stream index 0: literal bytes and branch opcodes.
pub const BCJ2_STREAM_MAIN: usize = 0;

/// Stream index 1: converted big-endian 32-bit targets for `CALL` (`0xE8`).
pub const BCJ2_STREAM_CALL: usize = 1;

/// Stream index 2: converted big-endian 32-bit targets for `JMP` (`0xE9`) and `Jcc` (`0x0F 0x8x`).
pub const BCJ2_STREAM_JUMP: usize = 2;

/// Stream index 3: range-coded conversion decision bits.
pub const BCJ2_STREAM_RC: usize = 3;

/// Decoder FSM states matching `src/filter/bcj2.rs`.
pub const BCJ2_DEC_STATE_ORIG_0: usize = BCJ2_NUM_STREAMS;
pub const BCJ2_DEC_STATE_ORIG_1: usize = BCJ2_NUM_STREAMS + 1;
pub const BCJ2_DEC_STATE_ORIG_2: usize = BCJ2_NUM_STREAMS + 2;
pub const BCJ2_DEC_STATE_ORIG_3: usize = BCJ2_NUM_STREAMS + 3;
pub const BCJ2_DEC_STATE_ORIG: usize = BCJ2_NUM_STREAMS + 4;
pub const BCJ2_DEC_STATE_OK: usize = BCJ2_NUM_STREAMS + 5;

/// Range coder model constants for BCJ2.
pub const BCJ2_NUM_MODEL_BITS: u32 = 11;
pub const BCJ2_BIT_MODEL_TOTAL: u16 = 2048;
pub const BCJ2_NUM_MOVE_BITS: u32 = 5;
pub const BCJ2_TOP_VALUE: u32 = 1 << 24; // 0x01000000

/// Initial probability value (`BIT_MODEL_TOTAL / 2 = 1024`).
pub const BCJ2_PROB_INIT: u16 = 1024;

/// Number of adaptive probability entries in BCJ2 (`2 + 256 = 258`).
pub const BCJ2_NUM_PROBS: usize = 2 + 256;

fn resetBcj2Probs(probs: []u16) {
    let i: usize = 0;
    while (i < probs.len) {
        probs[i] = BCJ2_PROB_INIT;
        i += 1;
    }
}

/// Default relative offset limit for `Bcj2Options` (240 MiB).
pub const BCJ2_RELATIVE_LIMIT_DEFAULT: u32 = 0x0F000000;

/// Maximum relative offset limit for `Bcj2Options` (2 GiB).
pub const BCJ2_RELATIVE_LIMIT_MAX: u32 = 1 << 31;

/// Default per-stream internal buffer size (16 KiB for encoder output buffering).
pub const BCJ2_OUTPUT_BUF_SIZE: usize = 1 << 14;

/// Returns true if stream index `s` carries 32-bit big-endian addresses (`CALL` or `JUMP`).
pub fn bcj2Is32BitStream(s: usize): bool {
    return s == BCJ2_STREAM_CALL or s == BCJ2_STREAM_JUMP;
}

/// Returns true if `(prev, byte)` is a BCJ2 x86 branch/call marker:
/// - `0xE8` (`CALL rel32`)
/// - `0xE9` (`JMP rel32`)
/// - `0x0F 0x80..=0x8F` (`Jcc rel32`)
pub fn bcj2IsMarker(prev: u8, b: u8): bool {
    return ((b & 0xFE) == 0xE8) or (prev == 0x0F and (b & 0xF0) == 0x80);
}

/// Maps a marker byte `b` and preceding byte `prev` to its probability slot (`0..258`).
pub fn bcj2ProbIndex(prev: u8, b: u8): usize {
    if (b == 0xE8) {
        return 2 + (prev as usize);
    } else if (b == 0xE9) {
        return 1;
    } else {
        return 0;
    }
}

/// Scans a 17-byte window (1 context byte + 16 payload bytes) and returns a 16-bit
/// bitmask with bit `i` set wherever `(window[i], window[i + 1])` is a BCJ2 marker.
pub fn bcj2MarkerMask16(window: []const u8): u16 {
    let mask: u16 = 0;
    let i: usize = 0;
    while (i < 16) {
        const is_m = bcj2IsMarker(window[i], window[i + 1]);
        if (is_m) {
            const shift: u4 = @intCast(i);
            mask |= @as(u16, 1) << shift;
        }
        i += 1;
    }
    return mask;
}

/// Returns true if any of the 16 payload bytes in `window[1..17]` is a BCJ2 marker.
pub fn bcj2ContainsMarker16(window: []const u8): bool {
    return bcj2MarkerMask16(window) != 0;
}

/// Returns the offset (`0..=16`) of the first BCJ2 marker in `window[1..17]`,
/// or `16` if no marker is present.
pub fn bcj2FirstMarker16(window: []const u8): usize {
    const mask = bcj2MarkerMask16(window);
    if (mask == 0) return 16;
    return @ctz(mask) as usize;
}

/// Returns the exact offset (`0..=32`) of the first BCJ2 marker in `window[1..33]`,
/// or `32` if none is present.
pub fn bcj2LiteralPrefixExact32(window: []const u8): usize {
    const m0 = bcj2MarkerMask16(window[0..17]);
    if (m0 != 0) {
        return @ctz(m0) as usize;
    }
    return 16 + bcj2FirstMarker16(window[16..33]);
}

/// Returns whole 16-byte halves (`0`, `16`, or `32`) free of BCJ2 markers in `window[1..33]`.
pub fn bcj2LiteralPrefixHalf32(window: []const u8): usize {
    if (bcj2ContainsMarker16(window[0..17])) {
        return 0;
    }
    if (bcj2ContainsMarker16(window[16..33])) {
        return 16;
    }
    return 32;
}

/// Returns the exact offset (`0..=64`) of the first BCJ2 marker in `window[1..65]`,
/// or `64` if none is present.
pub fn bcj2LiteralPrefix64(window: []const u8): usize {
    const m0 = bcj2MarkerMask16(window[0..17]);
    if (m0 != 0) return @ctz(m0) as usize;
    const m1 = bcj2MarkerMask16(window[16..33]);
    if (m1 != 0) return 16 + (@ctz(m1) as usize);
    const m2 = bcj2MarkerMask16(window[32..49]);
    if (m2 != 0) return 32 + (@ctz(m2) as usize);
    const m3 = bcj2MarkerMask16(window[48..65]);
    if (m3 != 0) return 48 + (@ctz(m3) as usize);
    return 64;
}

// ============================================================================
// Bcj2Options & Bcj2Streams
// ============================================================================

/// Encoding options for the BCJ2 x86 branch converter (`lzma_rust2::filter::bcj2::Bcj2Options`).
pub struct Bcj2Options {
    /// Expected total uncompressed input size, if known.
    /// When set, only branches whose target lies within `0..uncompressed_size`
    /// are converted, and total input size is validated on `finish()`.
    pub uncompressed_size: u64?,
    /// Limit for signed relative branch offsets in bytes (`-limit..limit`).
    /// Zero disables all conversion; maximum is `BCJ2_RELATIVE_LIMIT_MAX` (2 GiB).
    pub relative_limit: u32,

    /// Returns the default BCJ2 options (`uncompressed_size = null`, `relative_limit = 240 MiB`).
    pub static fn default(): Bcj2Options {
        return Bcj2Options {
            uncompressed_size: null,
            relative_limit: BCJ2_RELATIVE_LIMIT_DEFAULT,
        };
    }

    /// Creates BCJ2 options with an explicit expected uncompressed size.
    pub static fn withUncompressedSize(size: u64): Bcj2Options {
        return Bcj2Options {
            uncompressed_size: size,
            relative_limit: BCJ2_RELATIVE_LIMIT_DEFAULT,
        };
    }

    /// Creates BCJ2 options with custom size and relative offset limit.
    pub static fn init(uncompressed_size: u64?, relative_limit: u32): !Bcj2Options {
        if (relative_limit > BCJ2_RELATIVE_LIMIT_MAX) {
            return LzmaErrorSet.InvalidInput;
        }
        return Bcj2Options {
            uncompressed_size: uncompressed_size,
            relative_limit: relative_limit,
        };
    }

    /// Validates that `relative_limit <= BCJ2_RELATIVE_LIMIT_MAX`.
    pub fn validate(): !void {
        if (_.relative_limit > BCJ2_RELATIVE_LIMIT_MAX) {
            return LzmaErrorSet.InvalidInput;
        }
    }
}

/// Borrowed read-only view of the four BCJ2 raw streams.
pub struct Bcj2StreamSlices {
    pub main: []const u8,
    pub call: []const u8,
    pub jump: []const u8,
    pub range: []const u8,

    pub static fn init(
        main: []const u8,
        call: []const u8,
        jump: []const u8,
        range: []const u8,
    ): Bcj2StreamSlices {
        return Bcj2StreamSlices {
            main: main,
            call: call,
            jump: jump,
            range: range,
        };
    }

    /// Returns the total byte length across all 4 streams.
    pub fn totalSize(): usize {
        return _.main.len + _.call.len + _.jump.len + _.range.len;
    }

    /// Returns the slice for stream index `0..3`.
    pub fn get(idx: usize): []const u8 {
        return switch (idx) {
            BCJ2_STREAM_MAIN => _.main,
            BCJ2_STREAM_CALL => _.call,
            BCJ2_STREAM_JUMP => _.jump,
            BCJ2_STREAM_RC => _.range,
            else => _.main[0..0],
        };
    }
}

/// Owned four-stream output of BCJ2 encoding (`MAIN`, `CALL`, `JUMP`, `RC`).
pub struct Bcj2Streams {
    pub allocator: std.mem.Allocator,
    pub main: []u8,
    pub call: []u8,
    pub jump: []u8,
    pub range: []u8,

    /// Frees all four owned stream buffers.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.main); }
        unsafe { _.allocator.free(_.call); }
        unsafe { _.allocator.free(_.jump); }
        unsafe { _.allocator.free(_.range); }
    }

    /// Returns a borrowed `Bcj2StreamSlices` view of the 4 streams.
    pub fn asSlices(): Bcj2StreamSlices {
        return Bcj2StreamSlices {
            main: _.main,
            call: _.call,
            jump: _.jump,
            range: _.range,
        };
    }

    /// Returns the total byte length across all 4 streams.
    pub fn totalSize(): usize {
        return _.main.len + _.call.len + _.jump.len + _.range.len;
    }

    /// Returns true if all 4 streams are empty.
    pub fn isEmpty(): bool {
        return _.main.len == 0 and _.call.len == 0 and _.jump.len == 0 and _.range.len == 0;
    }
}

// ============================================================================
// Bcj2RangeDecoder & Bcj2RangeEncoder
// ============================================================================

/// Standalone BCJ2 arithmetic range decoder over the RC stream.
pub struct Bcj2RangeDecoder {
    pub buf: []const u8,
    pub pos: usize,
    pub range: u32,
    pub code: u32,
    pub initialized: bool,

    /// Initializes a `Bcj2RangeDecoder` from the raw RC stream slice.
    /// Reads the 5-byte header (leading `0x00` + 4-byte BE code) and validates `code != 0xFFFFFFFF`.
    pub static fn init(rc_stream: []const u8): !Bcj2RangeDecoder {
        if (rc_stream.len < 5) {
            return LzmaErrorSet.UnexpectedEof;
        }
        if (rc_stream[0] != 0x00) {
            return LzmaErrorSet.CorruptInput;
        }
        const code: u32 =
            ((rc_stream[1] as u32) << 24) |
            ((rc_stream[2] as u32) << 16) |
            ((rc_stream[3] as u32) << 8) |
            (rc_stream[4] as u32);
        if (code == 0xFFFFFFFF) {
            return LzmaErrorSet.CorruptInput;
        }
        return Bcj2RangeDecoder {
            buf: rc_stream,
            pos: 5,
            range: 0xFFFFFFFF,
            code: code,
            initialized: true,
        };
    }

    /// Normalizes the decoder when `range < BCJ2_TOP_VALUE`.
    pub fn normalize(*_): !void {
        if (_.range < BCJ2_TOP_VALUE) {
            if (_.pos >= _.buf.len) {
                return LzmaErrorSet.UnexpectedEof;
            }
            _.range <<= 8;
            _.code = (_.code << 8) | (_.buf[_.pos] as u32);
            _.pos += 1;
        }
    }

    /// Normalizes if `range < BCJ2_TOP_VALUE` and at least one byte remains (non-failing).
    pub fn tryNormalize(*_) {
        if (_.range < BCJ2_TOP_VALUE and _.pos < _.buf.len) {
            _.range <<= 8;
            _.code = (_.code << 8) | (_.buf[_.pos] as u32);
            _.pos += 1;
        }
    }

    /// Decodes a single adaptive bit using probability `prob` and updates `prob`.
    pub fn decodeBit(*_, prob: *u16): !u32 {
        try _.normalize();
        const ttt: u32 = prob.* as u32;
        const bound: u32 = (_.range >> BCJ2_NUM_MODEL_BITS) * ttt;
        if (_.code < bound) {
            _.range = bound;
            prob.* = @intCast(ttt + (((BCJ2_BIT_MODEL_TOTAL as u32) - ttt) >> BCJ2_NUM_MOVE_BITS));
            return 0;
        } else {
            _.range -= bound;
            _.code -= bound;
            prob.* = @intCast(ttt - (ttt >> BCJ2_NUM_MOVE_BITS));
            return 1;
        }
    }

    /// Returns true if the final range coder state has `code == 0`.
    pub fn isFinishedOk(): bool {
        return _.code == 0;
    }

    /// Returns the number of unread bytes remaining in the RC stream.
    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) return 0;
        return _.buf.len - _.pos;
    }
}

/// Growable-buffer BCJ2 arithmetic range encoder producing the RC stream.
pub struct Bcj2RangeEncoder {
    pub allocator: std.mem.Allocator,
    pub out: std.ArrayList(u8),
    pub low: u64,
    pub range: u32,
    pub cache_size: u64,
    pub cache: u8,
    pub finished: bool,

    pub static fn init(allocator: std.mem.Allocator): Bcj2RangeEncoder {
        return Bcj2RangeEncoder {
            allocator: allocator,
            out: .empty,
            low: 0,
            range: 0xFFFFFFFF,
            cache_size: 1,
            cache: 0,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        _.out.deinit(_.allocator);
    }

    pub fn reset(*_) {
        _.out.clearRetainingCapacity();
        _.low = 0;
        _.range = 0xFFFFFFFF;
        _.cache_size = 1;
        _.cache = 0;
        _.finished = false;
    }

    fn shiftLow(*_): !void {
        const low_hi: u32 = @truncate(_.low >> 32);
        if (low_hi != 0 or _.low < 0xFF000000) {
            let temp: u8 = _.cache;
            while (true) {
                try _.out.append(_.allocator, temp +% @as(u8, @truncate(low_hi)));
                temp = 0xFF;
                _.cache_size -= 1;
                if (_.cache_size == 0) break;
            }
            _.cache = @truncate(_.low >> 24);
        }
        _.cache_size += 1;
        _.low = (_.low & 0x00FFFFFF) << 8;
    }

    /// Encodes a single adaptive bit (0 or 1) using `prob` and updates `prob`.
    pub fn encodeBit(*_, prob: *u16, bit: u32): !void {
        const p: u32 = prob.* as u32;
        const bound: u32 = (_.range >> BCJ2_NUM_MODEL_BITS) * p;
        if (bit == 0) {
            _.range = bound;
            prob.* = @intCast(p + (((BCJ2_BIT_MODEL_TOTAL as u32) - p) >> BCJ2_NUM_MOVE_BITS));
        } else {
            _.low += bound as u64;
            _.range -= bound;
            prob.* = @intCast(p - (p >> BCJ2_NUM_MOVE_BITS));
        }
        if (_.range < BCJ2_TOP_VALUE) {
            _.range <<= 8;
            try _.shiftLow();
        }
    }

    /// Flushes the final 5 bytes of the range encoder state.
    pub fn finish(*_): !void {
        if (_.finished) return;
        let i: usize = 0;
        while (i < 5) {
            try _.shiftLow();
            i += 1;
        }
        _.finished = true;
    }

    /// Returns a read-only view of the encoded RC bytes.
    pub fn bytes(): []const u8 {
        return _.out.items;
    }

    /// Finishes if needed and transfers ownership of the RC byte buffer to the caller.
    pub fn toOwnedSlice(*_): ![]u8 {
        try _.finish();
        return try _.out.toOwnedSlice(_.allocator);
    }
}

// ============================================================================
// Bcj2Decoder (src/filter/bcj2/decode.rs)
// ============================================================================

/// Stateful BCJ2 4-stream decoder matching `lzma_rust2::filter::bcj2::decode::Bcj2Decoder`.
pub struct Bcj2Decoder {
    pub bufs: [BCJ2_NUM_STREAMS]usize,
    pub lims: [BCJ2_NUM_STREAMS]usize,
    pub dest: usize,
    pub state: usize,
    pub ip: u32,
    pub temp: [4]u8,
    pub range: u32,
    pub code: u32,
    pub probs: [BCJ2_NUM_PROBS]u16,

    /// Creates a freshly initialized `Bcj2Decoder`.
    pub static fn init(): Bcj2Decoder {
        return Bcj2Decoder {
            bufs: [0; BCJ2_NUM_STREAMS],
            lims: [0; BCJ2_NUM_STREAMS],
            dest: 0,
            state: BCJ2_DEC_STATE_OK,
            ip: 0,
            temp: [0; 4],
            range: 0,
            code: 0,
            probs: [BCJ2_PROB_INIT; BCJ2_NUM_PROBS],
        };
    }

    /// Resets the decoder state and probability table to initial values.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < BCJ2_NUM_STREAMS) {
            _.bufs[i] = 0;
            _.lims[i] = 0;
            i += 1;
        }
        _.dest = 0;
        _.state = BCJ2_DEC_STATE_OK;
        _.ip = 0;
        let t: usize = 0;
        while (t < 4) {
            _.temp[t] = 0;
            t += 1;
        }
        _.range = 0;
        _.code = 0;
        resetBcj2Probs(&_.probs);
    }

    /// Returns the current destination write cursor.
    pub fn getDest(): usize {
        return _.dest;
    }

    /// Sets the current destination write cursor.
    pub fn setDest(*_, d: usize) {
        _.dest = d;
    }

    /// Returns true if the decoder ended with `code == 0` and valid terminal state.
    pub fn isFinishedOk(): bool {
        return _.code == 0 and (_.state == BCJ2_STREAM_MAIN or _.state == BCJ2_DEC_STATE_ORIG or _.state == BCJ2_DEC_STATE_OK);
    }

    /// Decodes from four separate stream slices (`streams`) into `dest_buf`,
    /// advancing `_.bufs[0..4]` and `_.dest`.
    /// Returns `false` if corrupt RC/address data is encountered.
    pub fn decodeStreams(*_, streams: Bcj2StreamSlices, dest_buf: []u8): bool {
        const dest_lim = dest_buf.len;

        // Initialize 5-byte range coder header if range <= 5.
        if (_.range <= 5) {
            _.state = BCJ2_DEC_STATE_OK;
            while (_.range != 5) {
                if (_.range == 1 and _.code != 0) {
                    return false;
                }
                if (_.bufs[BCJ2_STREAM_RC] == _.lims[BCJ2_STREAM_RC]) {
                    _.state = BCJ2_STREAM_RC;
                    return true;
                }
                _.code = (_.code << 8) | (streams.range[_.bufs[BCJ2_STREAM_RC]] as u32);
                _.bufs[BCJ2_STREAM_RC] += 1;
                _.range += 1;
            }
            if (_.code == 0xFFFFFFFF) {
                return false;
            }
            _.range = 0xFFFFFFFF;
        } else if (_.state >= BCJ2_DEC_STATE_ORIG_0) {
            while (_.state <= BCJ2_DEC_STATE_ORIG_3) {
                const d = _.dest;
                if (d == dest_lim) {
                    return true;
                }
                dest_buf[d] = _.temp[_.state - BCJ2_DEC_STATE_ORIG_0];
                _.state += 1;
                _.dest = d + 1;
            }
        }

        const use_scan = (dest_lim - _.dest) >= 17;

        while (true) {
            if (bcj2Is32BitStream(_.state)) {
                _.state = BCJ2_DEC_STATE_OK;
            } else {
                if (_.range < BCJ2_TOP_VALUE) {
                    if (_.bufs[BCJ2_STREAM_RC] == _.lims[BCJ2_STREAM_RC]) {
                        _.state = BCJ2_STREAM_RC;
                        return true;
                    }
                    _.range <<= 8;
                    _.code = (_.code << 8) | (streams.range[_.bufs[BCJ2_STREAM_RC]] as u32);
                    _.bufs[BCJ2_STREAM_RC] += 1;
                }

                let src = _.bufs[BCJ2_STREAM_MAIN];
                let num = _.lims[BCJ2_STREAM_MAIN] - src;

                if (num == 0) {
                    _.state = BCJ2_STREAM_MAIN;
                    return true;
                }

                let dst = _.dest;
                if (num > (dest_lim - dst)) {
                    num = dest_lim - dst;
                    if (num == 0) {
                        _.state = BCJ2_DEC_STATE_ORIG;
                        return true;
                    }
                }

                const src_lim = src + num;

                if (_.temp[3] == 0x0F and (streams.main[src] & 0xF0) == 0x80) {
                    dest_buf[dst] = streams.main[src];
                } else {
                    let scan_end: usize = if (num >= 17) 0 else src_lim;
                    while (true) {
                        const b = streams.main[src];
                        dest_buf[dst] = b;
                        if (b != 0x0F) {
                            if ((b & 0xFE) == 0xE8) {
                                break;
                            }
                            dst += 1;
                            src += 1;
                            if (use_scan and src >= scan_end) {
                                scan_end = src_lim;
                                while (src_lim - src >= 16) {
                                    if (src_lim - src >= 32) {
                                        const win = streams.main[(src - 1)..(src + 32)];
                                        const sz = bcj2LiteralPrefixHalf32(win);
                                        const blk = win[1..];
                                        if (sz != 32 or blk[31] == 0x0F) {
                                            if (sz >= 16 and blk[15] != 0x0F) {
                                                @memcpy(dest_buf[dst..(dst + 16)], blk[0..16]);
                                                src += 16;
                                                dst += 16;
                                            }
                                            scan_end = src + 16;
                                            break;
                                        }
                                        @memcpy(dest_buf[dst..(dst + 32)], blk[0..32]);
                                        src += 32;
                                        dst += 32;
                                    } else {
                                        const win = streams.main[(src - 1)..(src + 16)];
                                        const blk = win[1..];
                                        if (bcj2ContainsMarker16(win) or blk[15] == 0x0F) {
                                            scan_end = src + 16;
                                            break;
                                        }
                                        @memcpy(dest_buf[dst..(dst + 16)], blk[0..16]);
                                        src += 16;
                                        dst += 16;
                                    }
                                }
                            }
                            if (src != src_lim) {
                                continue;
                            }
                            break;
                        }
                        dst += 1;
                        src += 1;
                        if (src == src_lim) {
                            break;
                        }
                        if ((streams.main[src] & 0xF0) != 0x80) {
                            continue;
                        }
                        dest_buf[dst] = streams.main[src];
                        break;
                    }
                }

                num = src - _.bufs[BCJ2_STREAM_MAIN];

                if (src == src_lim) {
                    _.temp[3] = streams.main[src - 1];
                    _.bufs[BCJ2_STREAM_MAIN] = src;
                    _.ip = _.ip +% @as(u32, @truncate(num));
                    _.dest += num;
                    _.state = if (_.bufs[BCJ2_STREAM_MAIN] == _.lims[BCJ2_STREAM_MAIN])
                        BCJ2_STREAM_MAIN
                    else
                        BCJ2_DEC_STATE_ORIG;
                    return true;
                }

                const marker_b = streams.main[src];
                const prev_b = if (num == 0) _.temp[3] else streams.main[src - 1];

                _.temp[3] = marker_b;
                _.bufs[BCJ2_STREAM_MAIN] = src + 1;
                num += 1;
                _.ip = _.ip +% @as(u32, @truncate(num));
                _.dest += num;

                const pidx = bcj2ProbIndex(prev_b, marker_b);
                const ttt: u32 = _.probs[pidx] as u32;
                const bound: u32 = (_.range >> BCJ2_NUM_MODEL_BITS) * ttt;
                if (_.code < bound) {
                    _.range = bound;
                    _.probs[pidx] = @intCast(ttt + (((BCJ2_BIT_MODEL_TOTAL as u32) - ttt) >> BCJ2_NUM_MOVE_BITS));
                    continue;
                }
                _.range -= bound;
                _.code -= bound;
                _.probs[pidx] = @intCast(ttt - (ttt >> BCJ2_NUM_MOVE_BITS));
            }

            // Decode converted 32-bit address from CALL or JUMP stream.
            const cj: usize = if (_.temp[3] == 0xE8) BCJ2_STREAM_CALL else BCJ2_STREAM_JUMP;
            const cur = _.bufs[cj];
            if (cur == _.lims[cj]) {
                _.state = cj;
                break;
            }
            if (_.lims[cj] - cur < 4) {
                return false;
            }

            const addr_slice = if (cj == BCJ2_STREAM_CALL) streams.call else streams.jump;
            let val: u32 = 0;
            if (v := readU32BE(addr_slice, cur)) {
                val = v;
            } else {
                return false;
            }
            _.bufs[cj] = cur + 4;

            _.ip = _.ip +% 4;
            val = val -% _.ip;

            const d = _.dest;
            const rem = dest_lim - d;
            if (rem < 4) {
                _.temp[0] = @truncate(val);
                if (rem > 0) dest_buf[d] = @truncate(val);
                val >>= 8;
                _.temp[1] = @truncate(val);
                if (rem > 1) dest_buf[d + 1] = @truncate(val);
                val >>= 8;
                _.temp[2] = @truncate(val);
                if (rem > 2) dest_buf[d + 2] = @truncate(val);
                val >>= 8;
                _.temp[3] = @truncate(val);
                _.dest = d + rem;
                _.state = BCJ2_DEC_STATE_ORIG_0 + rem;
                break;
            }

            * = writeU32LE(dest_buf, d, val);
            _.temp[3] = @truncate(val >> 24);
            _.dest = d + 4;
        }

        if (_.range < BCJ2_TOP_VALUE and _.bufs[BCJ2_STREAM_RC] != _.lims[BCJ2_STREAM_RC]) {
            _.range <<= 8;
            _.code = (_.code << 8) | (streams.range[_.bufs[BCJ2_STREAM_RC]] as u32);
            _.bufs[BCJ2_STREAM_RC] += 1;
        }

        return true;
    }

    /// Decodes a complete 4-stream BCJ2 payload into caller-provided `dest_buf` of
    /// exact length `uncompressed_size`, validating that RC finishes cleanly (`code == 0`)
    /// and no trailing bytes remain in any of the 4 streams.
    pub fn decodeExact(*_, streams: Bcj2StreamSlices, dest_buf: []u8): !void {
        _.reset();
        _.bufs[BCJ2_STREAM_MAIN] = 0;
        _.lims[BCJ2_STREAM_MAIN] = streams.main.len;
        _.bufs[BCJ2_STREAM_CALL] = 0;
        _.lims[BCJ2_STREAM_CALL] = streams.call.len;
        _.bufs[BCJ2_STREAM_JUMP] = 0;
        _.lims[BCJ2_STREAM_JUMP] = streams.jump.len;
        _.bufs[BCJ2_STREAM_RC] = 0;
        _.lims[BCJ2_STREAM_RC] = streams.range.len;
        _.dest = 0;

        if ((streams.call.len & 3) != 0 or (streams.jump.len & 3) != 0) {
            return LzmaErrorSet.InvalidData;
        }

        const ok = _.decodeStreams(streams, dest_buf);
        if (!ok) {
            return LzmaErrorSet.InvalidData;
        }

        if (_.dest != dest_buf.len) {
            return LzmaErrorSet.UnexpectedEof;
        }

        if (dest_buf.len == 0) {
            // For empty output, RC header must still be valid and code == 0.
            if (_.range != 0xFFFFFFFF) {
                return LzmaErrorSet.UnexpectedEof;
            }
            if (_.code != 0) {
                return LzmaErrorSet.InvalidData;
            }
        } else {
            if (_.state != BCJ2_STREAM_MAIN and _.state != BCJ2_DEC_STATE_ORIG) {
                return LzmaErrorSet.InvalidData;
            }
            if (_.code != 0) {
                return LzmaErrorSet.InvalidData;
            }
        }

        // Verify all 4 streams were completely consumed.
        let s: usize = 0;
        while (s < BCJ2_NUM_STREAMS) {
            if (_.bufs[s] != _.lims[s]) {
                return LzmaErrorSet.InvalidData;
            }
            s += 1;
        }
    }

    /// Allocates an output buffer of `uncompressed_size` bytes and decodes the 4 BCJ2 streams.
    /// Caller owns the returned slice.
    pub fn decodeAlloc(
        *_,
        allocator: std.mem.Allocator,
        streams: Bcj2StreamSlices,
        uncompressed_size: usize,
    ): ![]u8 {
        const out = try unsafe { allocator.alloc(u8, uncompressed_size) };
        errdefer { unsafe { allocator.free(out); } }
        try _.decodeExact(streams, out);
        return out;
    }
}

// ============================================================================
// Bcj2Reader (streaming slice-backed 4-stream reader)
// ============================================================================

/// Streaming BCJ2 reader over four raw stream slices (`MAIN`, `CALL`, `JUMP`, `RC`).
pub struct Bcj2Reader {
    pub streams: Bcj2StreamSlices,
    pub decoder_state: Bcj2Decoder,
    pub uncompressed_remaining: u64,
    pub finished: bool,
    pub has_failed: bool,

    /// Creates a new `Bcj2Reader` for the four input streams and declared `uncompressed_size`.
    pub static fn init(streams: Bcj2StreamSlices, uncompressed_size: u64): Bcj2Reader {
        let d = Bcj2Decoder.init();
        d.lims[BCJ2_STREAM_MAIN] = streams.main.len;
        d.lims[BCJ2_STREAM_CALL] = streams.call.len & ~@as(usize, 3);
        d.lims[BCJ2_STREAM_JUMP] = streams.jump.len & ~@as(usize, 3);
        d.lims[BCJ2_STREAM_RC] = streams.range.len;
        return Bcj2Reader {
            streams: streams,
            decoder_state: d,
            uncompressed_remaining: uncompressed_size,
            finished: false,
            has_failed: false,
        };
    }

    /// Returns the number of uncompressed output bytes remaining to be read.
    pub fn remaining(): u64 {
        return _.uncompressed_remaining;
    }

    /// Reads up to `buf.len` decoded bytes into `buf`.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) return 0;
        if (_.has_failed) return LzmaErrorSet.InvalidData;
        if (_.finished) return 0;

        let target_len: usize = buf.len;
        if ((target_len as u64) > _.uncompressed_remaining) {
            target_len = @intCast(_.uncompressed_remaining);
        }
        const dest_slice = buf[0..target_len];

        _.decoder_state.setDest(0);
        const ok = _.decoder_state.decodeStreams(_.streams, dest_slice);
        if (!ok) {
            _.has_failed = true;
            return LzmaErrorSet.InvalidData;
        }

        const produced = _.decoder_state.getDest();
        _.uncompressed_remaining -= produced as u64;

        if (_.uncompressed_remaining == 0) {
            if (_.decoder_state.state == BCJ2_STREAM_MAIN or
                _.decoder_state.state == BCJ2_DEC_STATE_ORIG or
                _.decoder_state.state == BCJ2_DEC_STATE_OK)
            {
                if (_.decoder_state.range <= 5) {
                    _.has_failed = true;
                    return LzmaErrorSet.UnexpectedEof;
                }
                if (_.decoder_state.code != 0) {
                    _.has_failed = true;
                    return LzmaErrorSet.InvalidData;
                }
                _.finished = true;
            } else {
                _.has_failed = true;
                return LzmaErrorSet.InvalidData;
            }
        } else if (produced == 0) {
            _.has_failed = true;
            return LzmaErrorSet.UnexpectedEof;
        }

        return produced;
    }

    /// Verifies that all declared output and all four input streams have been fully consumed.
    pub fn finish(*_): !void {
        if (_.has_failed) return LzmaErrorSet.InvalidData;
        if (_.uncompressed_remaining != 0) {
            return LzmaErrorSet.InvalidInput;
        }
        if (!_.finished) {
            let dummy: [1]u8 = [0];
            * = try _.read(&dummy);
        }
        if ((_.streams.call.len & 3) != 0 or (_.streams.jump.len & 3) != 0) {
            return LzmaErrorSet.InvalidData;
        }
        let s: usize = 0;
        while (s < BCJ2_NUM_STREAMS) {
            if (_.decoder_state.bufs[s] != _.decoder_state.lims[s]) {
                return LzmaErrorSet.InvalidData;
            }
            s += 1;
        }
    }

    /// Reads all remaining uncompressed output into a newly allocated slice and validates `finish()`.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        const total: usize = @intCast(_.uncompressed_remaining);
        const out = try unsafe { allocator.alloc(u8, total) };
        errdefer { unsafe { allocator.free(out); } }
        let filled: usize = 0;
        while (filled < total) {
            const n = try _.read(out[filled..]);
            if (n == 0) return LzmaErrorSet.UnexpectedEof;
            filled += n;
        }
        try _.finish();
        return out;
    }
}

// ============================================================================
// Bcj2Encoder (src/filter/bcj2/encode.rs)
// ============================================================================

/// Streaming BCJ2 encoder producing the four raw streams (`MAIN`, `CALL`, `JUMP`, `RC`)
/// matching `lzma_rust2::filter::bcj2::encode::{Bcj2Writer, Bcj2Encoder}`.
pub struct Bcj2Encoder {
    pub allocator: std.mem.Allocator,
    pub main_out: std.ArrayList(u8),
    pub call_out: std.ArrayList(u8),
    pub jump_out: std.ArrayList(u8),
    pub rc: Bcj2RangeEncoder,
    pub options: Bcj2Options,
    pub ip: u64,
    pub prev_byte: u8,
    pub probs: [BCJ2_NUM_PROBS]u16,
    pub pending: [5]u8,
    pub pending_size: usize,
    pub uncompressed_size: u64,
    pub finished: bool,

    /// Creates a new `Bcj2Encoder` with validated `options`.
    pub static fn init(allocator: std.mem.Allocator, options: Bcj2Options): !Bcj2Encoder {
        try options.validate();
        return Bcj2Encoder {
            allocator: allocator,
            main_out: .empty,
            call_out: .empty,
            jump_out: .empty,
            rc: Bcj2RangeEncoder.init(allocator),
            options: options,
            ip: 0,
            prev_byte: 0,
            probs: [BCJ2_PROB_INIT; BCJ2_NUM_PROBS],
            pending: [0; 5],
            pending_size: 0,
            uncompressed_size: 0,
            finished: false,
        };
    }

    /// Creates a new `Bcj2Encoder` with default options.
    pub static fn initDefault(allocator: std.mem.Allocator): Bcj2Encoder {
        return Bcj2Encoder {
            allocator: allocator,
            main_out: .empty,
            call_out: .empty,
            jump_out: .empty,
            rc: Bcj2RangeEncoder.init(allocator),
            options: Bcj2Options.default(),
            ip: 0,
            prev_byte: 0,
            probs: [BCJ2_PROB_INIT; BCJ2_NUM_PROBS],
            pending: [0; 5],
            pending_size: 0,
            uncompressed_size: 0,
            finished: false,
        };
    }

    /// Frees all internal stream buffers.
    pub fn deinit(*_) {
        _.main_out.deinit(_.allocator);
        _.call_out.deinit(_.allocator);
        _.jump_out.deinit(_.allocator);
        _.rc.deinit();
    }

    /// Resets the encoder to start a new independent stream while retaining capacities.
    pub fn reset(*_) {
        _.main_out.clearRetainingCapacity();
        _.call_out.clearRetainingCapacity();
        _.jump_out.clearRetainingCapacity();
        _.rc.reset();
        _.ip = 0;
        _.prev_byte = 0;
        resetBcj2Probs(&_.probs);
        let p: usize = 0;
        while (p < 5) {
            _.pending[p] = 0;
            p += 1;
        }
        _.pending_size = 0;
        _.uncompressed_size = 0;
        _.finished = false;
    }

    /// Returns the total number of uncompressed input bytes accepted so far.
    pub fn getUncompressedSize(): u64 {
        return _.uncompressed_size;
    }

    static fn appendU32BE(allocator: std.mem.Allocator, list: *std.ArrayList(u8), v: u32): !void {
        let tmp: [4]u8 = [0; 4];
        * = writeU32BE(&tmp, 0, v);
        try list.appendSlice(allocator, &tmp);
    }

    /// Core BCJ2 encoding loop matching `Bcj2Encoder::encode_inner`.
    fn encodeChunk(*_, buf: []const u8, is_finish: bool): !usize {
        let offset: usize = 0;
        let ip: u64 = _.ip;
        let start: usize = 0;
        let prev: u8 = _.prev_byte;
        const use_scan = buf.len >= 17;
        let scan_end: usize = if (use_scan) 0 else buf.len;

        while (true) {
            // Find the next branch/call marker byte.
            let found_marker: bool = false;
            let marker_byte: u8 = 0;

            while (offset < buf.len) {
                const b = buf[offset];
                if (bcj2IsMarker(prev, b)) {
                    found_marker = true;
                    marker_byte = b;
                    break;
                }
                prev = b;
                offset += 1;

                if (use_scan and b != 0x0F and offset >= scan_end) {
                    scan_end = buf.len;
                    while (buf.len - offset >= 16) {
                        if (buf.len - offset >= 32) {
                            const blk32 = buf[(offset - 1)..(offset + 32)];
                            const sz32 = bcj2LiteralPrefixExact32(blk32);
                            if (sz32 != 32) {
                                prev = blk32[sz32];
                                offset += sz32;
                                scan_end = offset + 16;
                                found_marker = true;
                                marker_byte = buf[offset];
                                break;
                            }
                            prev = blk32[32];
                            offset += 32;

                            while (buf.len - offset >= 64) {
                                const win64 = buf[(offset - 1)..(offset + 64)];
                                const sz64 = bcj2LiteralPrefix64(win64);
                                if (sz64 != 64) {
                                    prev = win64[sz64];
                                    offset += sz64;
                                    scan_end = offset + 16;
                                    found_marker = true;
                                    marker_byte = buf[offset];
                                    break;
                                }
                                prev = win64[64];
                                offset += 64;
                            }
                            if (found_marker) break;
                        } else {
                            const blk16 = buf[(offset - 1)..(offset + 16)];
                            const sz16 = bcj2FirstMarker16(blk16);
                            if (sz16 != 16) {
                                prev = blk16[sz16];
                                offset += sz16;
                                scan_end = offset + 16;
                                found_marker = true;
                                marker_byte = buf[offset];
                                break;
                            }
                            prev = blk16[16];
                            offset += 16;
                        }
                    }
                    if (found_marker) break;
                }
            }

            if (!found_marker) {
                break;
            }

            // Need 5 bytes (opcode + 4-byte rel32) unless finishing.
            if (buf.len - offset < 5 and !is_finish) {
                break;
            }

            // Write literal prefix + marker byte into MAIN stream.
            try _.main_out.appendSlice(_.allocator, buf[start..(offset + 1)]);
            ip += ((offset + 1) - start) as u64;

            let relative: u32 = 0;
            let convert: bool = false;
            if (buf.len - offset >= 5) {
                if (v := readU32LE(buf, offset + 1)) {
                    relative = v;
                }
                // Test signed interval [-relative_limit, relative_limit) with wrapping arithmetic.
                const limit = _.options.relative_limit;
                convert = ((relative +% limit) >> 1) < limit;

                if (expected_size := _.options.uncompressed_size) {
                    if (convert) {
                        const rel_signed: i64 = @as(i32, @bitCast(relative)) as i64;
                        const delta_signed: i64 = rel_signed + 4;
                        if (delta_signed >= 0) {
                            const delta_u64: u64 = @intCast(delta_signed);
                            const sum_res = @addWithOverflow(ip, delta_u64);
                            convert = (sum_res[1] == 0) and (sum_res[0] < expected_size);
                        } else {
                            const mag_u64: u64 = @intCast(-delta_signed);
                            if (ip < mag_u64) {
                                convert = false;
                            } else {
                                convert = (ip - mag_u64) < expected_size;
                            }
                        }
                    }
                }
            }

            const pidx = bcj2ProbIndex(prev, marker_byte);
            if (convert) {
                try _.rc.encodeBit(&_.probs[pidx], 1);
                ip += 4;
                const target: u32 = @as(u32, @truncate(ip)) +% relative;
                if (marker_byte == 0xE8) {
                    try Bcj2Encoder.appendU32BE(_.allocator, &_.call_out, target);
                } else {
                    try Bcj2Encoder.appendU32BE(_.allocator, &_.jump_out, target);
                }
                prev = @truncate(relative >> 24);
                offset += 5;
            } else {
                try _.rc.encodeBit(&_.probs[pidx], 0);
                prev = marker_byte;
                offset += 1;
            }

            start = offset;
        }

        if (offset > start) {
            try _.main_out.appendSlice(_.allocator, buf[start..offset]);
            ip += (offset - start) as u64;
        }

        _.ip = ip;
        _.prev_byte = prev;
        return offset;
    }

    /// Feeds a chunk of uncompressed x86 bytes into the streaming BCJ2 encoder.
    pub fn write(*_, input: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidInput;
        }
        const add_res = @addWithOverflow(_.uncompressed_size, input.len as u64);
        if (add_res[1] != 0) {
            return LzmaErrorSet.InvalidInput;
        }
        const next_size = add_res[0];
        if (expected := _.options.uncompressed_size) {
            if (next_size > expected) {
                return LzmaErrorSet.InvalidInput;
            }
        }

        let buf = input;
        while (_.pending_size != 0 and buf.len > 0) {
            const avail = 5 - _.pending_size;
            const take = if (buf.len < avail) buf.len else avail;
            @memcpy(_.pending[_.pending_size..(_.pending_size + take)], buf[0..take]);
            _.pending_size += take;
            buf = buf[take..];

            const consumed = try _.encodeChunk(_.pending[0.._.pending_size], false);
            const rem = _.pending_size - consumed;
            if (rem > 0 and consumed > 0) {
                let k: usize = 0;
                while (k < rem) {
                    _.pending[k] = _.pending[consumed + k];
                    k += 1;
                }
            }
            _.pending_size = rem;
        }

        if (buf.len > 0) {
            const consumed = try _.encodeChunk(buf, false);
            const rem = buf.len - consumed;
            _.pending_size = rem;
            if (rem > 0) {
                @memcpy(_.pending[0..rem], buf[consumed..]);
            }
        }

        _.uncompressed_size = next_size;
        return input.len;
    }

    /// Finishes encoding any held pending bytes and flushes the RC stream.
    pub fn finish(*_): !void {
        if (_.finished) return;
        if (expected := _.options.uncompressed_size) {
            if (expected != _.uncompressed_size) {
                return LzmaErrorSet.InvalidInput;
            }
        }
        * = try _.encodeChunk(_.pending[0.._.pending_size], true);
        _.pending_size = 0;
        try _.rc.finish();
        _.finished = true;
    }

    /// Returns a read-only `Bcj2StreamSlices` view of the encoded streams.
    pub fn streamsView(): Bcj2StreamSlices {
        return Bcj2StreamSlices {
            main: _.main_out.items,
            call: _.call_out.items,
            jump: _.jump_out.items,
            range: _.rc.bytes(),
        };
    }

    /// Finishes encoding and transfers ownership of all 4 streams as `Bcj2Streams`.
    pub fn finishToOwned(*_): !Bcj2Streams {
        try _.finish();
        const main_slice = try _.main_out.toOwnedSlice(_.allocator);
        errdefer { unsafe { _.allocator.free(main_slice); } }
        const call_slice = try _.call_out.toOwnedSlice(_.allocator);
        errdefer { unsafe { _.allocator.free(call_slice); } }
        const jump_slice = try _.jump_out.toOwnedSlice(_.allocator);
        errdefer { unsafe { _.allocator.free(jump_slice); } }
        const rc_slice = try _.rc.toOwnedSlice();
        errdefer { unsafe { _.allocator.free(rc_slice); } }
        return Bcj2Streams {
            allocator: _.allocator,
            main: main_slice,
            call: call_slice,
            jump: jump_slice,
            range: rc_slice,
        };
    }

    /// One-shot allocating BCJ2 encoder producing exact 4-stream `Bcj2Streams`.
    pub static fn encodeAlloc(
        allocator: std.mem.Allocator,
        input: []const u8,
        options: Bcj2Options,
    ): !Bcj2Streams {
        let enc = try Bcj2Encoder.init(allocator, options);
        defer enc.deinit();
        * = try enc.write(input);
        return try enc.finishToOwned();
    }
}

/// One-shot allocating BCJ2 encode helper with default options.
pub fn bcj2EncodeAlloc(allocator: std.mem.Allocator, input: []const u8): !Bcj2Streams {
    return try Bcj2Encoder.encodeAlloc(allocator, input, Bcj2Options.default());
}

/// One-shot allocating BCJ2 decode helper. Caller owns the returned slice.
pub fn bcj2DecodeAlloc(
    allocator: std.mem.Allocator,
    streams: Bcj2StreamSlices,
    uncompressed_size: usize,
): ![]u8 {
    let decoder = Bcj2Decoder.init();
    return try decoder.decodeAlloc(allocator, streams, uncompressed_size);
}

export {
    BCJ2_NUM_STREAMS,
    BCJ2_STREAM_MAIN,
    BCJ2_STREAM_CALL,
    BCJ2_STREAM_JUMP,
    BCJ2_STREAM_RC,
    BCJ2_DEC_STATE_ORIG_0,
    BCJ2_DEC_STATE_ORIG_1,
    BCJ2_DEC_STATE_ORIG_2,
    BCJ2_DEC_STATE_ORIG_3,
    BCJ2_DEC_STATE_ORIG,
    BCJ2_DEC_STATE_OK,
    BCJ2_NUM_MODEL_BITS,
    BCJ2_BIT_MODEL_TOTAL,
    BCJ2_NUM_MOVE_BITS,
    BCJ2_TOP_VALUE,
    BCJ2_NUM_PROBS,
    BCJ2_RELATIVE_LIMIT_DEFAULT,
    BCJ2_RELATIVE_LIMIT_MAX,
    BCJ2_OUTPUT_BUF_SIZE,
    bcj2Is32BitStream,
    bcj2IsMarker,
    bcj2ProbIndex,
    bcj2MarkerMask16,
    bcj2ContainsMarker16,
    bcj2FirstMarker16,
    bcj2LiteralPrefixExact32,
    bcj2LiteralPrefixHalf32,
    bcj2LiteralPrefix64,
    Bcj2Options,
    Bcj2StreamSlices,
    Bcj2Streams,
    Bcj2RangeDecoder,
    Bcj2RangeEncoder,
    Bcj2Decoder,
    Bcj2Reader,
    Bcj2Encoder,
    bcj2EncodeAlloc,
    bcj2DecodeAlloc,
};
