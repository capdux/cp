// Bitmap utilities for the advanced word-aligned hybrid (EWAH) bitmap.
// Ported 1:1 from Rust `gix-bitmap` 0.6.2 (`src/ewah.rs`).
const std = @import("std");

/// Number of bits used to store the running length count in an RLW word.
pub const RLW_RUNNING_BITS: u64 = 4 * 8;

/// Maximum running count representable in a single RLW word.
pub const RLW_LARGEST_RUNNING_COUNT: u64 = (@as(u64, 1) << @as(u6, @intCast(RLW_RUNNING_BITS))) - 1;

/// Error returned when decoding or encoding an EWAH bitmap fails.
pub enum EwahError {
    EofReadingNumBits,
    EofReadingChunkLength,
    ChunkLengthOverflow,
    EofReadingBitData,
    EofReadingRlw,
    WordCountExceedsU32,
    RlwOffsetExceedsU32,
    OutOfMemory,
}

/// Result of reading a big-endian `u32` prefix from a byte slice.
pub struct DecodedU32 {
    pub value: u32,
    pub rest: []const u8,
}

/// Read a big-endian `u32` from the start of `data`, returning the value and remaining slice.
pub fn decodeU32(data: []const u8): DecodedU32? {
    if (data.len < 4) {
        return null;
    }
    const b0: u32 = @as(u32, data[0]);
    const b1: u32 = @as(u32, data[1]);
    const b2: u32 = @as(u32, data[2]);
    const b3: u32 = @as(u32, data[3]);
    const val: u32 = (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    return DecodedU32 {
        value: val,
        rest: data[4..],
    };
}

/// Read a big-endian `u64` from an 8-byte slice.
fn readBeU64(bytes: []const u8): u64 {
    let val: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        val = (val << 8) | @as(u64, bytes[i]);
        i += 1;
    }
    return val;
}

/// Append a big-endian `u32` to a byte list.
fn writeBeU32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u32): !void {
    const buf: [4]u8 = [
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    try out.appendSlice(alloc, &buf);
}

/// Append a big-endian `u64` to a byte list.
fn writeBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    const buf: [8]u8 = [
        @as(u8, @intCast((value >> 56) & 0xFF)),
        @as(u8, @intCast((value >> 48) & 0xFF)),
        @as(u8, @intCast((value >> 40) & 0xFF)),
        @as(u8, @intCast((value >> 32) & 0xFF)),
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    try out.appendSlice(alloc, &buf);
}

/// Return the running length in words encoded in an RLW word.
pub fn rlwRunningLen(w: u64): u64 {
    return (w >> 1) & RLW_LARGEST_RUNNING_COUNT;
}

/// Return the running length in bits encoded in an RLW word.
pub fn rlwRunningLenBits(w: u64): u64 {
    return rlwRunningLen(w) * 64;
}

/// Return the number of literal words following an RLW word.
pub fn rlwLiteralWords(w: u64): u64 {
    return w >> @as(u6, @intCast(1 + RLW_RUNNING_BITS));
}

/// Return `true` if the run bit of an RLW word is set (1-bits run).
pub fn rlwRunbitIsSet(w: u64): bool {
    return (w & 1) == 1;
}

/// A growable collection of `u64` words that are seen as a stream of individual bits.
pub struct EwahVec {
    pub num_bits_raw: u32,
    pub bits: std.ArrayList(u64),
    /// RLW is an offset into the `bits` buffer, so `1` translates into `bits[1]` essentially.
    pub rlw: u64,

    /// Release memory held by the bitmap word buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bits.deinit(alloc);
    }

    /// Clone this bitmap using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !EwahVec {
        let cloned: std.ArrayList(u64) = .empty;
        try cloned.appendSlice(alloc, _.bits.items);
        return EwahVec {
            num_bits_raw: _.num_bits_raw,
            bits: cloned,
            rlw: _.rlw,
        };
    }

    /// Create a bitmap from a sequence of bit values.
    ///
    /// The resulting bitmap uses a literal-only EWAH representation.
    /// Returns `null` if `bit_values.len` exceeds `u32::MAX`.
    pub static fn fromBits(alloc: std.mem.Allocator, bit_values: []const bool): !EwahVec? {
        if (bit_values.len > 0xFFFFFFFF) {
            return null;
        }
        const num_bits_u32: u32 = @as(u32, @intCast(bit_values.len));
        const literal_word_count: usize = if (bit_values.len == 0) 0 else ((bit_values.len - 1) / 64) + 1;

        let words: std.ArrayList(u64) = .empty;
        errdefer words.deinit(alloc);
        try words.ensureTotalCapacity(alloc, 1 + literal_word_count);

        const rlw_header: u64 = @as(u64, @intCast(literal_word_count)) << @as(u6, @intCast(1 + RLW_RUNNING_BITS));
        try words.append(alloc, rlw_header);

        let offset: usize = 0;
        while (offset < bit_values.len) {
            const chunk_end: usize = if (offset + 64 < bit_values.len) offset + 64 else bit_values.len;
            let word: u64 = 0;
            let idx: usize = 0;
            while (offset + idx < chunk_end) {
                if (bit_values[offset + idx]) {
                    word |= (@as(u64, 1) << @as(u6, @intCast(idx)));
                }
                idx += 1;
            }
            try words.append(alloc, word);
            offset = chunk_end;
        }

        return EwahVec {
            num_bits_raw: num_bits_u32,
            bits: words,
            rlw: 0,
        };
    }

    /// Write the bitmap as EWAH bytes to `out`.
    ///
    /// These bytes can be parsed again with `decode()`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): EwahError? {
        if (_.bits.items.len > 0xFFFFFFFF) {
            return EwahError.WordCountExceedsU32;
        }
        if (_.rlw > 0xFFFFFFFF) {
            return EwahError.RlwOffsetExceedsU32;
        }
        const len_u32: u32 = @as(u32, @intCast(_.bits.items.len));
        const rlw_u32: u32 = @as(u32, @intCast(_.rlw));

        writeBeU32(out, alloc, _.num_bits_raw) catch return EwahError.OutOfMemory;
        writeBeU32(out, alloc, len_u32) catch return EwahError.OutOfMemory;
        for (word of _.bits.items) {
            writeBeU64(out, alloc, word) catch return EwahError.OutOfMemory;
        }
        writeBeU32(out, alloc, rlw_u32) catch return EwahError.OutOfMemory;
        return null;
    }

    /// Call `callback(ctx, index)` for each bit that is true, given the index of the bit
    /// that identifies it uniquely within the bit array.
    /// If `callback` returns `false`, iteration stops and `false` is returned.
    /// Returns `false` if the bitmap is malformed; `true` if iteration completed normally.
    pub fn forEachSetBit(
        comptime Ctx: type,
        ctx: *Ctx,
        callback: fn (*Ctx, usize): bool,
    ): bool {
        const total_bits: usize = _.numBits();
        let bit_pos: usize = 0;
        let word_idx: usize = 0;
        const words = _.bits.items;

        while (word_idx < words.len) {
            const word = words[word_idx];
            word_idx += 1;

            const run_len_u64 = rlwRunningLenBits(word);
            if (run_len_u64 > std.math.maxInt(usize)) {
                return false;
            }
            const run_len: usize = @as(usize, @intCast(run_len_u64));
            const add_res = @addWithOverflow(bit_pos, run_len);
            if (add_res[1] != 0) {
                return false;
            }
            const end_pos: usize = add_res[0];
            if (end_pos > total_bits) {
                return false;
            }

            if (rlwRunbitIsSet(word)) {
                let r: usize = 0;
                while (r < run_len) {
                    if (!callback(ctx, bit_pos)) {
                        return false;
                    }
                    bit_pos += 1;
                    r += 1;
                }
            } else {
                bit_pos = end_pos;
            }

            const lit_count: u64 = rlwLiteralWords(word);
            let l: u64 = 0;
            while (l < lit_count) {
                if (word_idx >= words.len) {
                    return false;
                }
                const lit_word = words[word_idx];
                word_idx += 1;

                if (bit_pos >= total_bits) {
                    return false;
                }
                const remaining: usize = total_bits - bit_pos;
                const bits_in_word: usize = if (remaining < 64) remaining else 64;
                if (bits_in_word < 64 and (lit_word >> @as(u6, @intCast(bits_in_word))) != 0) {
                    return false;
                }
                let bi: usize = 0;
                while (bi < bits_in_word) {
                    if ((lit_word & (@as(u64, 1) << @as(u6, @intCast(bi)))) != 0) {
                        if (!callback(ctx, bit_pos)) {
                            return false;
                        }
                    }
                    bit_pos += 1;
                    bi += 1;
                }
                l += 1;
            }
        }
        return true;
    }

    /// The amount of bits this bitmap is currently holding.
    pub fn numBits(): usize {
        return @as(usize, @intCast(_.num_bits_raw));
    }
}

/// Result of decoding an EWAH bitmap from a byte slice.
pub struct DecodedEwah {
    pub bitmap: EwahVec,
    pub rest: []const u8,
}

/// Outcome of `decode`, holding either the decoded bitmap or an `EwahError`.
pub union DecodeResult {
    ok: DecodedEwah,
    err: EwahError,
}

/// Decode `data` as an EWAH bitmap.
pub fn decode(alloc: std.mem.Allocator, data: []const u8): DecodeResult {
    const num_bits_res = decodeU32(data) ?? return DecodeResult { err: EwahError.EofReadingNumBits };
    const num_bits = num_bits_res.value;
    const after_num_bits = num_bits_res.rest;

    const len_res = decodeU32(after_num_bits) ?? return DecodeResult { err: EwahError.EofReadingChunkLength };
    const word_len: usize = @as(usize, @intCast(len_res.value));
    const after_len = len_res.rest;

    const mul_res = @mulWithOverflow(word_len, @sizeOf(u64));
    if (mul_res[1] != 0) {
        return DecodeResult { err: EwahError.ChunkLengthOverflow };
    }
    const word_bytes_len: usize = mul_res[0];
    if (after_len.len < word_bytes_len) {
        return DecodeResult { err: EwahError.EofReadingBitData };
    }

    let bits_bytes = after_len[0..word_bytes_len];
    const after_bits = after_len[word_bytes_len..];

    let buf: std.ArrayList(u64) = .empty;
    buf.ensureTotalCapacity(alloc, word_len) catch return DecodeResult { err: EwahError.OutOfMemory };

    let i: usize = 0;
    while (i < word_len) {
        const w = readBeU64(bits_bytes[0..8]);
        bits_bytes = bits_bytes[8..];
        buf.appendAssumeCapacity(w);
        i += 1;
    }

    const rlw_opt = decodeU32(after_bits);
    if (rlw_opt == null) {
        buf.deinit(alloc);
        return DecodeResult { err: EwahError.EofReadingRlw };
    }
    const rlw_res = rlw_opt.?;

    return DecodeResult {
        ok: DecodedEwah {
            bitmap: EwahVec {
                num_bits_raw: num_bits,
                bits: buf,
                rlw: @as(u64, rlw_res.value),
            },
            rest: rlw_res.rest,
        },
    };
}
