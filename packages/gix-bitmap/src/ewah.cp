const std = @import("std");

pub const RLW_RUNNING_BITS: u64 = 4 * 8;
pub const RLW_LARGEST_RUNNING_COUNT: u64 = (@as(u64, 1) << @as(u6, @intCast(RLW_RUNNING_BITS))) - 1;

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

pub struct DecodedU32 {
    pub value: u32,
    pub rest: []const u8,
}

pub fn decodeU32(data: []const u8): DecodedU32? {
    if (data.len < 4) return null;
    return DecodedU32 { value: std.mem.readInt(u32, data[0..4], .big), rest: data[4..] };
}

fn writeBeU32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, value, .big);
    try out.appendSlice(alloc, &buf);
}

fn writeBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, value, .big);
    try out.appendSlice(alloc, &buf);
}

pub fn rlwRunningLen(w: u64): u64 { return (w >> 1) & RLW_LARGEST_RUNNING_COUNT; }
pub fn rlwRunningLenBits(w: u64): u64 { return rlwRunningLen(w) * 64; }
pub fn rlwLiteralWords(w: u64): u64 { return w >> @as(u6, @intCast(1 + RLW_RUNNING_BITS)); }
pub fn rlwRunbitIsSet(w: u64): bool { return (w & 1) == 1; }

pub struct EwahVec {
    pub num_bits_raw: u32,
    pub bits: std.ArrayList(u64),
    pub rlw: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.bits.deinit(alloc); }

    pub fn clone(alloc: std.mem.Allocator): !EwahVec {
        let cloned: std.ArrayList(u64) = .empty;
        try cloned.appendSlice(alloc, _.bits.items);
        return EwahVec { num_bits_raw: _.num_bits_raw, bits: cloned, rlw: _.rlw };
    }

    pub static fn fromBits(alloc: std.mem.Allocator, bit_values: []const bool): !EwahVec? {
        if (bit_values.len > 0xFFFFFFFF) return null;
        const literal_word_count: usize = if (bit_values.len == 0) 0 else ((bit_values.len - 1) / 64) + 1;
        let words: std.ArrayList(u64) = .empty;
        errdefer words.deinit(alloc);
        try words.ensureTotalCapacity(alloc, 1 + literal_word_count);
        try words.append(alloc, @as(u64, @intCast(literal_word_count)) << @as(u6, @intCast(1 + RLW_RUNNING_BITS)));

        let offset: usize = 0;
        while (offset < bit_values.len) {
            const chunk_end = if (offset + 64 < bit_values.len) offset + 64 else bit_values.len;
            let word: u64 = 0;
            let idx: usize = 0;
            while (offset + idx < chunk_end) {
                if (bit_values[offset + idx]) word |= (@as(u64, 1) << @as(u6, @intCast(idx)));
                idx += 1;
            }
            try words.append(alloc, word);
            offset = chunk_end;
        }
        return EwahVec { num_bits_raw: @as(u32, @intCast(bit_values.len)), bits: words, rlw: 0 };
    }

    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): EwahError? {
        if (_.bits.items.len > 0xFFFFFFFF) return EwahError.WordCountExceedsU32;
        if (_.rlw > 0xFFFFFFFF) return EwahError.RlwOffsetExceedsU32;
        writeBeU32(out, alloc, _.num_bits_raw) catch return EwahError.OutOfMemory;
        writeBeU32(out, alloc, @as(u32, @intCast(_.bits.items.len))) catch return EwahError.OutOfMemory;
        for (word of _.bits.items) {
            writeBeU64(out, alloc, word) catch return EwahError.OutOfMemory;
        }
        writeBeU32(out, alloc, @as(u32, @intCast(_.rlw))) catch return EwahError.OutOfMemory;
        return null;
    }

    pub fn forEachSetBit(comptime Ctx: type, ctx: *Ctx, callback: fn (*Ctx, usize): bool): bool {
        const total_bits: usize = _.numBits();
        let bit_pos: usize = 0;
        let word_idx: usize = 0;
        const words = _.bits.items;

        while (word_idx < words.len) {
            const word = words[word_idx];
            word_idx += 1;

            const run_len_u64 = rlwRunningLenBits(word);
            if (run_len_u64 > std.math.maxInt(usize)) return false;
            const run_len: usize = @as(usize, @intCast(run_len_u64));
            const add_res = @addWithOverflow(bit_pos, run_len);
            if (add_res[1] != 0 or add_res[0] > total_bits) return false;

            if (rlwRunbitIsSet(word)) {
                let r: usize = 0;
                while (r < run_len) {
                    if (!callback(ctx, bit_pos)) return false;
                    bit_pos += 1;
                    r += 1;
                }
            } else {
                bit_pos = add_res[0];
            }

            const lit_count = rlwLiteralWords(word);
            let l: u64 = 0;
            while (l < lit_count) {
                if (word_idx >= words.len or bit_pos >= total_bits) return false;
                const lit_word = words[word_idx];
                word_idx += 1;
                const remaining = total_bits - bit_pos;
                const bits_in_word = if (remaining < 64) remaining else 64;
                if (bits_in_word < 64 and (lit_word >> @as(u6, @intCast(bits_in_word))) != 0) return false;
                let bi: usize = 0;
                while (bi < bits_in_word) {
                    if ((lit_word & (@as(u64, 1) << @as(u6, @intCast(bi)))) != 0) {
                        if (!callback(ctx, bit_pos)) return false;
                    }
                    bit_pos += 1;
                    bi += 1;
                }
                l += 1;
            }
        }
        return true;
    }

    pub fn numBits(): usize { return @as(usize, @intCast(_.num_bits_raw)); }
}

pub struct DecodedEwah { pub bitmap: EwahVec, pub rest: []const u8 }
pub union(enum) DecodeResult { ok: DecodedEwah, err: EwahError }

pub fn decode(alloc: std.mem.Allocator, data: []const u8): DecodeResult {
    const num_bits_res = decodeU32(data) ?? return DecodeResult { err: EwahError.EofReadingNumBits };
    const len_res = decodeU32(num_bits_res.rest) ?? return DecodeResult { err: EwahError.EofReadingChunkLength };
    const word_len: usize = @as(usize, @intCast(len_res.value));

    const mul_res = @mulWithOverflow(word_len, @sizeOf(u64));
    if (mul_res[1] != 0) return DecodeResult { err: EwahError.ChunkLengthOverflow };
    if (len_res.rest.len < mul_res[0]) return DecodeResult { err: EwahError.EofReadingBitData };

    let bits_bytes = len_res.rest[0..mul_res[0]];
    let buf: std.ArrayList(u64) = .empty;
    buf.ensureTotalCapacity(alloc, word_len) catch return DecodeResult { err: EwahError.OutOfMemory };

    let i: usize = 0;
    while (i < word_len) {
        buf.appendAssumeCapacity(std.mem.readInt(u64, bits_bytes[0..8], .big));
        bits_bytes = bits_bytes[8..];
        i += 1;
    }

    const rlw_opt = decodeU32(len_res.rest[mul_res[0]..]);
    if (rlw_opt == null) {
        buf.deinit(alloc);
        return DecodeResult { err: EwahError.EofReadingRlw };
    }
    const rlw_res = rlw_opt.?;
    return DecodeResult {
        ok: DecodedEwah {
            bitmap: EwahVec { num_bits_raw: num_bits_res.value, bits: buf, rlw: @as(u64, rlw_res.value) },
            rest: rlw_res.rest,
        },
    };
}
