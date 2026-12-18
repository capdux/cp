//! Core LZMA decompression state machine, header parser, and raw `LzmaDecoder`.

const std = @import("std");
import { Error } from "./error.cp";
import { DecompressOptions } from "./options.cp";
import { ByteCursor, ByteSink, Vec2D } from "./util.cp";
import { LzBuffer, LzCircularBuffer } from "./lzbuffer.cp";
import { BitTree, LenDecoder, RangeDecoder } from "./decode_rangecoder.cp";

/// Maximum input data that can be processed in one iteration.
/// Worst case: log2((2^11 / 31) ^ 22) + 26 < 160 bits = 20 bytes.
pub const MAX_REQUIRED_INPUT: usize = 20;

/// Processing mode for decompression.
pub enum ProcessingMode {
    /// Streaming mode: assume more chunks may arrive in subsequent calls.
    Partial,
    /// Synchronous mode: confirm end-of-stream has been reached.
    Finish,
}

/// Result of a single decompression step.
pub enum ProcessingStatus {
    Continue,
    Finished,
}

/// LZMA `(lc, lp, pb)` decompression properties.
pub struct LzmaProperties {
    /// Number of literal context bits (`0..=8`).
    pub lc: u32,
    /// Number of literal position bits (`0..=4`).
    pub lp: u32,
    /// Number of position bits (`0..=4`).
    pub pb: u32,

    /// Validates that `lc <= 8`, `lp <= 4`, and `pb <= 4`.
    pub fn validate() -> anyerror!void {
        if (_.lc > 8 or _.lp > 4 or _.pb > 4) {
            return error.LzmaError;
        }
    }
}

/// LZMA decompression parameters parsed from the 5- or 13-byte LZMA header.
pub struct LzmaParams {
    pub properties: LzmaProperties,
    pub dict_size: u32,
    pub unpacked_size: u64?,

    /// Create a new instance of LZMA parameters directly.
    pub static fn new(properties: LzmaProperties, dict_size: u32, unpacked_size: u64?) -> LzmaParams {
        return LzmaParams {
            properties: properties,
            dict_size: dict_size,
            unpacked_size: unpacked_size,
        };
    }

    /// Read LZMA parameters from the LZMA stream header.
    pub static fn readHeader(input: *ByteCursor, options: *const DecompressOptions) -> anyerror!LzmaParams {
        // Properties byte
        const props = input.readU8() catch return error.HeaderTooShort;
        let pb: u32 = @as(u32, props);
        if (pb >= 225) {
            return error.LzmaError;
        }
        const lc: u32 = pb % 9;
        pb = pb / 9;
        const lp: u32 = pb % 5;
        pb = pb / 5;

        // Dictionary size (clamped to minimum 4096 bytes)
        const dict_size_provided = input.readU32Le() catch return error.HeaderTooShort;
        const dict_size: u32 = if (dict_size_provided < 0x1000) 0x1000 else dict_size_provided;

        // Unpacked size
        let unpacked_size: u64? = null;
        switch (options.unpacked_size) {
            .ReadFromHeader => {
                const provided = input.readU64Le() catch return error.HeaderTooShort;
                if (provided == 0xFFFF_FFFF_FFFF_FFFF) {
                    unpacked_size = null;
                } else {
                    unpacked_size = provided;
                }
            },
            .ReadHeaderButUseProvided => |x| {
                * = input.readU64Le() catch return error.HeaderTooShort;
                unpacked_size = x;
            },
            .UseProvided => |x| {
                unpacked_size = x;
            },
        }

        return LzmaParams {
            properties: LzmaProperties { lc: lc, lp: lp, pb: pb },
            dict_size: dict_size,
            unpacked_size: unpacked_size,
        };
    }
}

/// Internal LZMA probability model and decoding state machine.
pub struct DecoderState {
    allocator: std.mem.Allocator,
    partial_input_buf: [MAX_REQUIRED_INPUT]u8,
    partial_input_len: usize,
    pub lzma_props: LzmaProperties,
    unpacked_size: u64?,
    literal_probs: Vec2D,
    pos_slot_decoder: [4]BitTree,
    align_decoder: BitTree,
    pos_decoders: [115]u16,
    is_match: [192]u16,
    is_rep: [12]u16,
    is_rep_g0: [12]u16,
    is_rep_g1: [12]u16,
    is_rep_g2: [12]u16,
    is_rep_0long: [192]u16,
    state: usize,
    rep: [4]usize,
    len_decoder: LenDecoder,
    rep_len_decoder: LenDecoder,

    pub static fn new(
        allocator: std.mem.Allocator,
        lzma_props: LzmaProperties,
        unpacked_size: u64?,
    ) -> anyerror!DecoderState {
        try lzma_props.validate();
        const lit_shift: u6 = @intCast(lzma_props.lc + lzma_props.lp);
        const lit_rows: usize = @as(usize, 1) << lit_shift;
        let literal_probs = try Vec2D.init(allocator, 0x400, lit_rows, 0x300);
        errdefer literal_probs.deinit();

        let pos_slot: [4]BitTree = undefined;
        let ps_init: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < ps_init) {
                pos_slot[k].deinit();
                k += 1;
            }
        }
        while (ps_init < 4) {
            pos_slot[ps_init] = try BitTree.new(allocator, 6);
            ps_init += 1;
        }

        let align_dec = try BitTree.new(allocator, 4);
        errdefer align_dec.deinit();

        let len_dec = try LenDecoder.new(allocator);
        errdefer len_dec.deinit();

        let rep_len_dec = try LenDecoder.new(allocator);
        errdefer rep_len_dec.deinit();

        let ds = DecoderState {
            allocator: allocator,
            partial_input_buf: undefined,
            partial_input_len: 0,
            lzma_props: lzma_props,
            unpacked_size: unpacked_size,
            literal_probs: literal_probs,
            pos_slot_decoder: pos_slot,
            align_decoder: align_dec,
            pos_decoders: undefined,
            is_match: undefined,
            is_rep: undefined,
            is_rep_g0: undefined,
            is_rep_g1: undefined,
            is_rep_g2: undefined,
            is_rep_0long: undefined,
            state: 0,
            rep: [0, 0, 0, 0],
            len_decoder: len_dec,
            rep_len_decoder: rep_len_dec,
        };
        @memset(&ds.partial_input_buf, 0);
        @memset(&ds.pos_decoders, 0x400);
        @memset(&ds.is_match, 0x400);
        @memset(&ds.is_rep, 0x400);
        @memset(&ds.is_rep_g0, 0x400);
        @memset(&ds.is_rep_g1, 0x400);
        @memset(&ds.is_rep_g2, 0x400);
        @memset(&ds.is_rep_0long, 0x400);
        return ds;
    }

    pub fn deinit(*_) {
        _.literal_probs.deinit();
        for (i of 0..4) {
            _.pos_slot_decoder[i].deinit();
        }
        _.align_decoder.deinit();
        _.len_decoder.deinit();
        _.rep_len_decoder.deinit();
    }

    /// Resets probability tables and state, reusing allocations whenever `lc + lp` is unchanged.
    pub fn resetState(*_, new_props: LzmaProperties) -> anyerror!void {
        try new_props.validate();
        if (_.lzma_props.lc + _.lzma_props.lp == new_props.lc + new_props.lp) {
            _.literal_probs.fill(0x400);
        } else {
            const lit_shift: u6 = @intCast(new_props.lc + new_props.lp);
            const lit_rows: usize = @as(usize, 1) << lit_shift;
            const next_lit = try Vec2D.init(_.allocator, 0x400, lit_rows, 0x300);
            _.literal_probs.deinit();
            _.literal_probs = next_lit;
        }

        _.lzma_props = new_props;
        for (i of 0..4) {
            _.pos_slot_decoder[i].reset();
        }
        _.align_decoder.reset();
        @memset(&_.pos_decoders, 0x400);
        @memset(&_.is_match, 0x400);
        @memset(&_.is_rep, 0x400);
        @memset(&_.is_rep_g0, 0x400);
        @memset(&_.is_rep_g1, 0x400);
        @memset(&_.is_rep_g2, 0x400);
        @memset(&_.is_rep_0long, 0x400);
        _.state = 0;
        _.rep = [0, 0, 0, 0];
        _.len_decoder.reset();
        _.rep_len_decoder.reset();
        _.partial_input_len = 0;
    }

    pub fn setUnpackedSize(*_, unpacked_size: u64?) {
        _.unpacked_size = unpacked_size;
    }

    /// Synchronous decompression until unpacked size or end-of-stream marker is reached.
    pub fn process(*_, output: *LzBuffer, rangecoder: *RangeDecoder) -> anyerror!void {
        try _.processMode(output, rangecoder, ProcessingMode.Finish);
    }

    /// Streaming decompression processing all complete symbols available in the current chunk.
    pub fn processStream(*_, output: *LzBuffer, rangecoder: *RangeDecoder) -> anyerror!void {
        try _.processMode(output, rangecoder, ProcessingMode.Partial);
    }

    fn processNextInner(
        *_,
        output: *LzBuffer,
        rangecoder: *RangeDecoder,
        update: bool,
    ) -> anyerror!ProcessingStatus {
        const pb_shift: u6 = @intCast(_.lzma_props.pb);
        const pos_state = output.len() & ((@as(usize, 1) << pb_shift) - 1);

        // Literal
        if (!(try rangecoder.decodeBit(&_.is_match[(_.state << 4) + pos_state], update))) {
            const byte = try _.decodeLiteral(output, rangecoder, update);
            if (update) {
                try output.appendLiteral(byte);
                if (_.state < 4) {
                    _.state = 0;
                } else if (_.state < 10) {
                    _.state = _.state - 3;
                } else {
                    _.state = _.state - 6;
                }
            }
            return ProcessingStatus.Continue;
        }

        // LZ match
        let match_len: usize = 0;
        if (try rangecoder.decodeBit(&_.is_rep[_.state], update)) {
            // Repeated distance from LRU
            if (!(try rangecoder.decodeBit(&_.is_rep_g0[_.state], update))) {
                if (!(try rangecoder.decodeBit(&_.is_rep_0long[(_.state << 4) + pos_state], update))) {
                    // Short rep (length 1)
                    if (update) {
                        _.state = if (_.state < 7) 9 else 11;
                        const dist = _.rep[0] + 1;
                        try output.appendLz(1, dist);
                    }
                    return ProcessingStatus.Continue;
                }
            } else {
                let idx: usize = 0;
                if (!(try rangecoder.decodeBit(&_.is_rep_g1[_.state], update))) {
                    idx = 1;
                } else if (!(try rangecoder.decodeBit(&_.is_rep_g2[_.state], update))) {
                    idx = 2;
                } else {
                    idx = 3;
                }
                if (update) {
                    const dist = _.rep[idx];
                    let i = idx;
                    while (i > 0) {
                        _.rep[i] = _.rep[i - 1];
                        i -= 1;
                    }
                    _.rep[0] = dist;
                }
            }

            match_len = try _.rep_len_decoder.decode(rangecoder, pos_state, update);
            if (update) {
                _.state = if (_.state < 7) 8 else 11;
            }
        } else {
            // New distance
            if (update) {
                _.rep[3] = _.rep[2];
                _.rep[2] = _.rep[1];
                _.rep[1] = _.rep[0];
            }

            match_len = try _.len_decoder.decode(rangecoder, pos_state, update);
            if (update) {
                _.state = if (_.state < 7) 7 else 10;
            }

            const rep_0 = try _.decodeDistance(rangecoder, match_len, update);
            if (update) {
                _.rep[0] = rep_0;
                if (_.rep[0] == 0xFFFF_FFFF) {
                    if (rangecoder.isFinishedOk()) {
                        return ProcessingStatus.Finished;
                    }
                    return error.LzmaError;
                }
            }
        }

        if (update) {
            match_len += 2;
            const dist = _.rep[0] + 1;
            try output.appendLz(match_len, dist);
        }

        return ProcessingStatus.Continue;
    }

    fn processNext(*_, output: *LzBuffer, rangecoder: *RangeDecoder) -> anyerror!ProcessingStatus {
        return _.processNextInner(output, rangecoder, true);
    }

    fn tryProcessNext(*_, output: *LzBuffer, buf: []const u8, range: u32, code: u32) -> bool {
        let temp = ByteCursor.init(buf);
        let rc = RangeDecoder.fromParts(&temp, range, code);
        * = _.processNextInner(output, &rc, false) catch return false;
        return true;
    }

    fn readPartialInputBuf(*_, rangecoder: *RangeDecoder) {
        const start = _.partial_input_len;
        if (start < MAX_REQUIRED_INPUT) {
            const n = rangecoder.readInto(_.partial_input_buf[start..]);
            _.partial_input_len += n;
        }
    }

    fn processMode(*_, output: *LzBuffer, rangecoder: *RangeDecoder, mode: ProcessingMode) -> anyerror!void {
        while (true) {
            if (unpacked := _.unpacked_size) {
                if (@as(u64, @intCast(output.len())) >= unpacked) {
                    break;
                }
            } else {
                const done = switch (mode) {
                    .Partial => rangecoder.isEof() and _.partial_input_len == 0,
                    .Finish => rangecoder.isFinishedOk() and _.partial_input_len == 0,
                };
                if (done) {
                    break;
                }
            }

            if (_.partial_input_len > 0) {
                _.readPartialInputBuf(rangecoder);
                const tmp_copy = _.partial_input_buf;
                const avail = _.partial_input_len;

                if (mode == ProcessingMode.Partial and
                    avail < MAX_REQUIRED_INPUT and
                    !_.tryProcessNext(output, tmp_copy[0..avail], rangecoder.range, rangecoder.code))
                {
                    return;
                }

                let tmp_reader = ByteCursor.init(tmp_copy[0..avail]);
                let tmp_rc = RangeDecoder.fromParts(&tmp_reader, rangecoder.range, rangecoder.code);
                const res = try _.processNext(output, &tmp_rc);

                rangecoder.set(tmp_rc.range, tmp_rc.code);

                const consumed = tmp_reader.pos;
                const new_len = avail - consumed;
                if (new_len > 0) {
                    @memcpy(_.partial_input_buf[0..new_len], tmp_copy[consumed..avail]);
                }
                _.partial_input_len = new_len;

                if (res == ProcessingStatus.Finished) {
                    break;
                }
            } else {
                const buf = rangecoder.stream.fillBuf();
                if (mode == ProcessingMode.Partial and
                    buf.len < MAX_REQUIRED_INPUT and
                    !_.tryProcessNext(output, buf, rangecoder.range, rangecoder.code))
                {
                    _.readPartialInputBuf(rangecoder);
                    return;
                }

                const res = try _.processNext(output, rangecoder);
                if (res == ProcessingStatus.Finished) {
                    break;
                }
            }
        }

        if (expected_len := _.unpacked_size) {
            if (mode == ProcessingMode.Finish and expected_len != @as(u64, @intCast(output.len()))) {
                return error.LzmaError;
            }
        }
    }

    fn decodeLiteral(*_, output: *LzBuffer, rangecoder: *RangeDecoder, update: bool) -> anyerror!u8 {
        const prev_byte: usize = @as(usize, output.lastOr(0));
        let result: usize = 1;
        const lp_shift: u6 = @intCast(_.lzma_props.lp);
        const lc_shift: u6 = @intCast(_.lzma_props.lc);
        const prev_shift: u6 = @intCast(8 - _.lzma_props.lc);
        const lit_state = ((output.len() & ((@as(usize, 1) << lp_shift) - 1)) << lc_shift) +
            (prev_byte >> prev_shift);
        const probs = _.literal_probs.rowSliceMut(lit_state);

        if (_.state >= 7) {
            let match_byte: usize = @as(usize, try output.lastN(_.rep[0] + 1));
            while (result < 0x100) {
                const match_bit = (match_byte >> 7) & 1;
                match_byte <<= 1;
                const bit_bool = try rangecoder.decodeBit(&probs[((1 + match_bit) << 8) + result], update);
                const bit: usize = if (bit_bool) 1 else 0;
                result = (result << 1) ^ bit;
                if (match_bit != bit) {
                    break;
                }
            }
        }

        while (result < 0x100) {
            const bit_bool = try rangecoder.decodeBit(&probs[result], update);
            const bit: usize = if (bit_bool) 1 else 0;
            result = (result << 1) ^ bit;
        }

        return @as(u8, @truncate(result - 0x100));
    }

    fn decodeDistance(*_, rangecoder: *RangeDecoder, length: usize, update: bool) -> anyerror!usize {
        const len_state: usize = if (length > 3) 3 else length;
        const pos_slot: usize = @as(usize, try _.pos_slot_decoder[len_state].parse(rangecoder, update));
        if (pos_slot < 4) {
            return pos_slot;
        }

        const num_direct_bits: usize = (pos_slot >> 1) - 1;
        const db_shift: u6 = @intCast(num_direct_bits);
        let result: usize = (2 ^ (pos_slot & 1)) << db_shift;

        if (pos_slot < 14) {
            const rev = try rangecoder.parseReverseBitTree(
                num_direct_bits,
                &_.pos_decoders,
                result - pos_slot,
                update,
            );
            result += @as(usize, rev);
        } else {
            const direct = try rangecoder.get(num_direct_bits - 4);
            result += @as(usize, direct) << 4;
            const align_bits = try _.align_decoder.parseReverse(rangecoder, update);
            result += @as(usize, align_bits);
        }

        return result;
    }
}

/// Raw decoder for LZMA streams.
pub struct LzmaDecoder {
    allocator: std.mem.Allocator,
    params: LzmaParams,
    memlimit: usize,
    state: DecoderState,

    pub static fn new(
        allocator: std.mem.Allocator,
        params: LzmaParams,
        memlimit: usize?,
    ) -> anyerror!LzmaDecoder {
        const st = try DecoderState.new(allocator, params.properties, params.unpacked_size);
        return LzmaDecoder {
            allocator: allocator,
            params: params,
            memlimit: memlimit orelse std.math.maxInt(usize),
            state: st,
        };
    }

    /// Resets the decoder state, optionally overriding the expected unpacked size.
    pub fn reset(*_, new_unpacked_size: (u64?)?) -> anyerror!void {
        try _.state.resetState(_.params.properties);
        if (u := new_unpacked_size) {
            _.state.setUnpackedSize(u);
        }
    }

    /// Decompresses raw LZMA payload bytes from `input` into `output`.
    pub fn decompress(*_, input: *ByteCursor, output: *ByteSink) -> anyerror!void {
        let lz_buf = LzBuffer {
            Circular: LzCircularBuffer.fromStream(
                _.allocator,
                output,
                @as(usize, _.params.dict_size),
                _.memlimit,
            ),
        };
        errdefer lz_buf.deinit();

        let rangecoder = RangeDecoder.new(input) catch return error.LzmaError;
        try _.state.process(&lz_buf, &rangecoder);
        try lz_buf.finish();
    }

    pub fn deinit(*_) {
        _.state.deinit();
    }
}
