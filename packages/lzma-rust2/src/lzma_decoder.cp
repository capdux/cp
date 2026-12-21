// lzma-rust2/src/lzma_decoder.cp
// LZMA1 decoder, 13-byte .lzma header parser, streaming LzmaReader, sans-I/O LzmaStream,
// and one-shot decoding helpers matching crates.io/lzma-rust2@0.26.0
// (src/decoder.rs & src/lzma_reader.rs).

const std = @import("std");
import { readU32LE, readU64LE, writeU32LE, writeU64LE } from "cap:bin";
import { LzmaErrorSet } from "./error.cp";
import {
    STATES,
    LIT_STATES,
    POS_STATES_MAX,
    MATCH_LEN_MIN,
    MATCH_LEN_MAX,
    DIST_STATES,
    DIST_SLOTS,
    DIST_MODEL_START,
    DIST_MODEL_END,
    ALIGN_BITS,
    ALIGN_SIZE,
    REPS,
    LC_MAX,
    LP_MAX,
    PB_MAX,
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    PROB_INIT,
    State,
    getDistState,
    LzmaProps,
    initProbs,
} from "./state.cp";
import { RangeDecoder } from "./range_coder.cp";
import {
    LzDecoder,
    normalizeDictSize,
    computeEffectiveDictSize,
    LZ_SPEC_OUTPUT_MAX,
} from "./lz_decoder.cp";

/// Number of low-range length symbols (2..9).
pub const LOW_SYMBOLS: usize = 8;
/// Number of mid-range length symbols (10..17).
pub const MID_SYMBOLS: usize = 8;
/// Number of high-range length symbols (18..273).
pub const HIGH_SYMBOLS: usize = 256;

/// Standard `.lzma` file header size in bytes (1 props + 4 dict_size + 8 uncompressed_size).
pub const LZMA_HEADER_SIZE: usize = 13;

/// Distance value indicating the LZMA End-Of-Payload Marker (EOPM).
pub const LZMA_END_MARKER_DIST: u32 = 0xFFFFFFFF;

/// Sentinel uncompressed size value in `.lzma` header meaning "unknown size (use EOPM)".
pub const LZMA_UNKNOWN_SIZE: u64 = 0xFFFFFFFFFFFFFFFF;

/// Maximum valid `.lzma` properties byte (`(4 * 5 + 4) * 9 + 8 == 224`).
pub const LZMA_PROPS_BYTE_MAX: u8 = 224;

/// Bytes required to initialize the LZMA arithmetic range decoder.
pub const RC_INIT_SIZE: usize = 5;

/// Worst-case input bytes consumed by a single LZMA symbol.
pub const IN_REQUIRED: usize = 20;

/// Carry buffer capacity for incremental sans-I/O decoding.
pub const CARRY_CAP: usize = 2 * IN_REQUIRED;

/// Maximum bytes drained per streaming step.
pub const DRAIN_SIZE_MAX: usize = 4096;

/// Maximum output bytes decoded in a single sans-I/O pass.
pub const PASS_OUTPUT_MAX: usize = 64 * 1024;

/// Total probability entries in `dist_special` across distance slots 4..13.
pub const DIST_SPECIAL_LEN: usize = 124;

/// Start offsets in `dist_special` for distance slots `4..13` (indexed by `slot - 4`).
pub const DIST_SPECIAL_INDEX: [10]usize = [0, 2, 4, 8, 12, 20, 28, 44, 60, 92];

/// End offsets in `dist_special` for distance slots `4..13` (indexed by `slot - 4`).
pub const DIST_SPECIAL_END: [10]usize = [2, 4, 8, 12, 20, 28, 44, 60, 92, 124];

/// Returns the probability model size in bytes for literal context/position bits `(lc, lp)`.
pub fn lzmaProbabilityModelSize(lc: u32, lp: u32): u32 {
    const shift: u5 = @intCast(lc + lp);
    return @as(u32, 2 * 0x300) << shift;
}

/// Calculates the memory usage in KiB required for LZMA decompression.
pub fn lzmaGetMemoryUsage(dict_size: u32, lc: u32, lp: u32): !u32 {
    if (lc > LC_MAX or lp > LP_MAX) {
        return LzmaErrorSet.UnsupportedProperties;
    }
    const norm_dict = try normalizeDictSize(dict_size);
    return 10 + (norm_dict / 1024) + (lzmaProbabilityModelSize(lc, lp) / 1024);
}

/// Calculates the memory usage in KiB required for LZMA decompression from a properties byte.
pub fn lzmaGetMemoryUsageByProps(dict_size: u32, props_byte: u8): !u32 {
    if (dict_size > DICT_SIZE_MAX) {
        return LzmaErrorSet.DictSizeTooLarge;
    }
    if (props_byte > LZMA_PROPS_BYTE_MAX) {
        return LzmaErrorSet.UnsupportedProperties;
    }
    const rem: u32 = (props_byte as u32) % 45;
    const lp: u32 = rem / 9;
    const lc: u32 = rem - lp * 9;
    return lzmaGetMemoryUsage(dict_size, lc, lp);
}

/// Calculates additional memory in KiB required by speculative tail decoding.
pub fn lzmaSpeculationMemoryUsage(lc: u32, lp: u32): u32 {
    return (lzmaProbabilityModelSize(lc, lp) + (LZ_SPEC_OUTPUT_MAX as u32)) / 1024;
}

/// Decodes an LZMA1 properties byte (`0..=224`) into `(lc, lp, pb)` without enforcing
/// the LZMA2-only `lc + lp <= 4` constraint.
pub fn decodeLzma1PropsByte(props_byte: u8): !LzmaProps {
    if (props_byte > LZMA_PROPS_BYTE_MAX) {
        return LzmaErrorSet.UnsupportedProperties;
    }
    let p: u32 = props_byte as u32;
    const pb: u32 = p / 45;
    p -= pb * 45;
    const lp: u32 = p / 9;
    const lc: u32 = p - lp * 9;
    if (lc > LC_MAX or lp > LP_MAX or pb > PB_MAX) {
        return LzmaErrorSet.UnsupportedProperties;
    }
    return LzmaProps { lc: lc, lp: lp, pb: pb };
}

/// Encodes LZMA1 `(lc, lp, pb)` into a properties byte (`0..=224`).
pub fn encodeLzma1PropsByte(lc: u32, lp: u32, pb: u32): !u8 {
    if (lc > LC_MAX or lp > LP_MAX or pb > PB_MAX) {
        return LzmaErrorSet.UnsupportedProperties;
    }
    return ((pb * 5 + lp) * 9 + lc) as u8;
}

/// Decodes match/rep lengths (`2..=273`) using 3-tier probability trees (`low`, `mid`, `high`).
pub struct LengthDecoder {
    pub choice: [2]u16,
    pub low: [POS_STATES_MAX][LOW_SYMBOLS]u16,
    pub mid: [POS_STATES_MAX][MID_SYMBOLS]u16,
    pub high: [HIGH_SYMBOLS]u16,

    /// Creates a `LengthDecoder` with all probabilities initialized to `PROB_INIT` (1024).
    pub static fn init(): LengthDecoder {
        let ld = LengthDecoder {
            choice: [PROB_INIT; 2],
            low: [[PROB_INIT; LOW_SYMBOLS]; POS_STATES_MAX],
            mid: [[PROB_INIT; MID_SYMBOLS]; POS_STATES_MAX],
            high: [PROB_INIT; HIGH_SYMBOLS],
        };
        return ld;
    }

    /// Resets all probability entries back to `PROB_INIT` (1024).
    pub fn reset(*_) {
        initProbs(_.choice[0..]);
        let i: usize = 0;
        while (i < POS_STATES_MAX) {
            initProbs(_.low[i][0..]);
            initProbs(_.mid[i][0..]);
            i += 1;
        }
        initProbs(_.high[0..]);
    }

    /// Returns a value copy of this length decoder.
    pub fn clone(): LengthDecoder {
        return _.*;
    }

    /// Decodes a length in `2..=273` for the given `pos_state`.
    pub fn decode(*_, pos_state: usize, rc: *RangeDecoder): !u32 {
        const c0 = try rc.decodeBit(&_.choice[0]);
        if (c0 == 0) {
            const sym = try rc.decodeBitTree(_.low[pos_state][0..]);
            return sym + (MATCH_LEN_MIN as u32);
        }
        const c1 = try rc.decodeBit(&_.choice[1]);
        if (c1 == 0) {
            const sym = try rc.decodeBitTree(_.mid[pos_state][0..]);
            return sym + (MATCH_LEN_MIN as u32) + (LOW_SYMBOLS as u32);
        }
        const sym = try rc.decodeBitTree(_.high[0..]);
        return sym + (MATCH_LEN_MIN as u32) + (LOW_SYMBOLS as u32) + (MID_SYMBOLS as u32);
    }
}

/// Probability model for a single literal context (`0x300` = 768 probabilities).
pub struct LiteralSubdecoder {
    pub probs: [0x300]u16,

    /// Creates a `LiteralSubdecoder` initialized to `PROB_INIT`.
    pub static fn init(): LiteralSubdecoder {
        return LiteralSubdecoder {
            probs: [PROB_INIT; 0x300],
        };
    }

    /// Resets all 768 probabilities to `PROB_INIT`.
    pub fn reset(*_) {
        initProbs(_.probs[0..]);
    }

    /// Returns a value copy of this subdecoder.
    pub fn clone(): LiteralSubdecoder {
        return _.*;
    }

    /// Decodes a normal literal byte (when the LZMA state is a literal state).
    pub fn decodeNormal(*_, rc: *RangeDecoder): !u8 {
        let symbol: u32 = 1;
        while (symbol < 0x100) {
            const bit = try rc.decodeBit(&_.probs[symbol as usize]);
            symbol = (symbol << 1) | bit;
        }
        return @truncate(symbol);
    }

    /// Decodes a matched literal byte (when the previous symbol was a match/rep),
    /// using `match_byte_in` (the byte at `rep0` distance) as bit-level context.
    pub fn decodeMatched(*_, match_byte_in: u8, rc: *RangeDecoder): !u8 {
        let symbol: u32 = 1;
        let match_byte: u32 = match_byte_in as u32;
        let offset: u32 = 0x100;
        while (symbol < 0x100) {
            match_byte <<= 1;
            const match_bit: u32 = match_byte & offset;
            const idx: usize = (offset + match_bit + symbol) as usize;
            const bit = try rc.decodeBit(&_.probs[idx]);
            symbol = (symbol << 1) | bit;
            offset &= (0 -% bit) ^ ~match_bit;
        }
        return @truncate(symbol);
    }

    /// Decodes a literal byte into `lz`, selecting normal or matched mode based on `state`.
    pub fn decode(
        *_,
        state: *State,
        rep0: u32,
        lz: *LzDecoder,
        rc: *RangeDecoder,
    ): !void {
        let byte_val: u8 = 0;
        if (state.isLiteral()) {
            byte_val = try _.decodeNormal(rc);
        } else {
            const match_b = lz.getByte(rep0 as usize);
            byte_val = try _.decodeMatched(match_b, rc);
        }
        lz.putByte(byte_val);
        state.updateLiteral();
    }
}

/// Collection of `2^(lc + lp)` literal subdecoders indexed by previous byte and stream position.
pub struct LiteralDecoder {
    pub allocator: std.mem.Allocator,
    pub lc: u32,
    pub lp: u32,
    pub literal_pos_mask: u32,
    pub sub_decoders: []LiteralSubdecoder,

    /// Allocates `1 << (lc + lp)` literal subdecoders initialized to `PROB_INIT`.
    pub static fn init(allocator: std.mem.Allocator, lc: u32, lp: u32): !LiteralDecoder {
        if (lc > LC_MAX or lp > LP_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        const shift: u5 = @intCast(lc + lp);
        const count: usize = @as(usize, 1) << shift;
        let subs = unsafe { allocator.alloc(LiteralSubdecoder, count) } catch return LzmaErrorSet.OutOfMemory;
        let i: usize = 0;
        while (i < count) {
            subs[i] = LiteralSubdecoder.init();
            i += 1;
        }
        const lp_shift: u5 = @intCast(lp);
        return LiteralDecoder {
            allocator: allocator,
            lc: lc,
            lp: lp,
            literal_pos_mask: (@as(u32, 1) << lp_shift) - 1,
            sub_decoders: subs,
        };
    }

    /// Releases the subdecoder array.
    pub fn deinit(*_) {
        if (_.sub_decoders.len > 0) {
            unsafe { _.allocator.free(_.sub_decoders); }
            _.sub_decoders = _.sub_decoders[0..0];
        }
    }

    /// Resets every literal subdecoder to `PROB_INIT`.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.sub_decoders.len) {
            _.sub_decoders[i].reset();
            i += 1;
        }
    }

    /// Deep-clones this `LiteralDecoder` using `allocator`.
    pub fn tryClone(allocator: std.mem.Allocator): !LiteralDecoder {
        const count = _.sub_decoders.len;
        let subs = unsafe { allocator.alloc(LiteralSubdecoder, count) } catch return LzmaErrorSet.OutOfMemory;
        @memcpy(subs, _.sub_decoders);
        return LiteralDecoder {
            allocator: allocator,
            lc: _.lc,
            lp: _.lp,
            literal_pos_mask: _.literal_pos_mask,
            sub_decoders: subs,
        };
    }

    /// Returns the number of allocated subdecoders (`1 << (lc + lp)`).
    pub fn subDecoderCount(): usize {
        return _.sub_decoders.len;
    }

    /// Computes the subdecoder index from `prev_byte` and current dictionary `pos`.
    pub fn getSubCoderIndex(prev_byte: u32, pos: u32): usize {
        const low_shift: u5 = @intCast(8 - _.lc);
        const high_shift: u5 = @intCast(_.lc);
        const low: u32 = prev_byte >> low_shift;
        const high: u32 = (pos & _.literal_pos_mask) << high_shift;
        return (low + high) as usize;
    }

    /// Decodes a single literal byte into `lz` using the active subdecoder.
    pub fn decode(
        *_,
        state: *State,
        rep0: u32,
        lz: *LzDecoder,
        rc: *RangeDecoder,
    ): !void {
        const prev_b: u32 = lz.getByte(0) as u32;
        const cur_pos: u32 = @truncate(lz.getPos());
        const idx = _.getSubCoderIndex(prev_b, cur_pos);
        try _.sub_decoders[idx].decode(state, rep0, lz, rc);
    }
}

/// Statistics collected by `LzmaDecoder` during decompression.
pub struct LzmaDecoderStats {
    pub lc: u32,
    pub lp: u32,
    pub pb: u32,
    pub state: u8,
    pub reps: [REPS]u32,
    pub symbols_decoded: u64,
    pub literals_decoded: u64,
    pub matches_decoded: u64,
    pub short_reps_decoded: u64,
    pub long_reps_decoded: u64,
    pub end_marker_detected: bool,
}

/// Core LZMA1 symbol decoder (`lzma_rust2::decoder::LzmaDecoder`).
///
/// Decodes literals (normal and matched), new matches (with dist slot, reverse bit tree,
/// direct bits, and align bits), short reps, and long reps (`rep0..rep3`), and detects
/// the end-of-payload marker (`dist == 0xFFFFFFFF`).
pub struct LzmaDecoder {
    pub allocator: std.mem.Allocator,
    pub lc: u32,
    pub lp: u32,
    pub pb: u32,
    pub pos_mask: u32,
    pub reps: [REPS]u32,
    pub state: State,
    pub is_match: [STATES][POS_STATES_MAX]u16,
    pub is_rep: [STATES]u16,
    pub is_rep0: [STATES]u16,
    pub is_rep1: [STATES]u16,
    pub is_rep2: [STATES]u16,
    pub is_rep0_long: [STATES][POS_STATES_MAX]u16,
    pub dist_slots: [DIST_STATES][DIST_SLOTS]u16,
    pub dist_special: [DIST_SPECIAL_LEN]u16,
    pub dist_align: [ALIGN_SIZE]u16,
    pub literal_decoder: LiteralDecoder,
    pub match_len_decoder: LengthDecoder,
    pub rep_len_decoder: LengthDecoder,
    pub symbols_decoded: u64,
    pub literals_decoded: u64,
    pub matches_decoded: u64,
    pub short_reps_decoded: u64,
    pub long_reps_decoded: u64,

    /// Creates a new `LzmaDecoder` for properties `(lc, lp, pb)`.
    pub static fn init(
        allocator: std.mem.Allocator,
        lc: u32,
        lp: u32,
        pb: u32,
    ): !LzmaDecoder {
        if (lc > LC_MAX or lp > LP_MAX or pb > PB_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        const lit = try LiteralDecoder.init(allocator, lc, lp);
        const pb_shift: u5 = @intCast(pb);
        return LzmaDecoder {
            allocator: allocator,
            lc: lc,
            lp: lp,
            pb: pb,
            pos_mask: (@as(u32, 1) << pb_shift) - 1,
            reps: [0; REPS],
            state: State.init(),
            is_match: [[PROB_INIT; POS_STATES_MAX]; STATES],
            is_rep: [PROB_INIT; STATES],
            is_rep0: [PROB_INIT; STATES],
            is_rep1: [PROB_INIT; STATES],
            is_rep2: [PROB_INIT; STATES],
            is_rep0_long: [[PROB_INIT; POS_STATES_MAX]; STATES],
            dist_slots: [[PROB_INIT; DIST_SLOTS]; DIST_STATES],
            dist_special: [PROB_INIT; DIST_SPECIAL_LEN],
            dist_align: [PROB_INIT; ALIGN_SIZE],
            literal_decoder: lit,
            match_len_decoder: LengthDecoder.init(),
            rep_len_decoder: LengthDecoder.init(),
            symbols_decoded: 0,
            literals_decoded: 0,
            matches_decoded: 0,
            short_reps_decoded: 0,
            long_reps_decoded: 0,
        };
    }

    /// Creates a new `LzmaDecoder` from an `LzmaProps` struct.
    pub static fn initFromProps(allocator: std.mem.Allocator, props: LzmaProps): !LzmaDecoder {
        return LzmaDecoder.init(allocator, props.lc, props.lp, props.pb);
    }

    /// Creates a new `LzmaDecoder` from an encoded LZMA1 properties byte (`0..=224`).
    pub static fn initFromPropsByte(allocator: std.mem.Allocator, props_byte: u8): !LzmaDecoder {
        const props = try decodeLzma1PropsByte(props_byte);
        return LzmaDecoder.init(allocator, props.lc, props.lp, props.pb);
    }

    /// Releases the literal subdecoder array.
    pub fn deinit(*_) {
        _.literal_decoder.deinit();
    }

    /// Resets all probability models, repeat distances, and FSM state.
    pub fn reset(*_) {
        _.reps = [0 as u32; REPS];
        _.state.reset();
        let i: usize = 0;
        while (i < STATES) {
            initProbs(_.is_match[i][0..]);
            initProbs(_.is_rep0_long[i][0..]);
            i += 1;
        }
        initProbs(_.is_rep[0..]);
        initProbs(_.is_rep0[0..]);
        initProbs(_.is_rep1[0..]);
        initProbs(_.is_rep2[0..]);
        let d: usize = 0;
        while (d < DIST_STATES) {
            initProbs(_.dist_slots[d][0..]);
            d += 1;
        }
        initProbs(_.dist_special[0..]);
        initProbs(_.dist_align[0..]);
        _.literal_decoder.reset();
        _.match_len_decoder.reset();
        _.rep_len_decoder.reset();
    }

    /// Deep-clones this `LzmaDecoder` (used for speculative tail decoding).
    pub fn tryClone(allocator: std.mem.Allocator): !LzmaDecoder {
        const lit = try _.literal_decoder.tryClone(allocator);
        return LzmaDecoder {
            allocator: allocator,
            lc: _.lc,
            lp: _.lp,
            pb: _.pb,
            pos_mask: _.pos_mask,
            reps: _.reps,
            state: _.state,
            is_match: _.is_match,
            is_rep: _.is_rep,
            is_rep0: _.is_rep0,
            is_rep1: _.is_rep1,
            is_rep2: _.is_rep2,
            is_rep0_long: _.is_rep0_long,
            dist_slots: _.dist_slots,
            dist_special: _.dist_special,
            dist_align: _.dist_align,
            literal_decoder: lit,
            match_len_decoder: _.match_len_decoder.clone(),
            rep_len_decoder: _.rep_len_decoder.clone(),
            symbols_decoded: _.symbols_decoded,
            literals_decoded: _.literals_decoded,
            matches_decoded: _.matches_decoded,
            short_reps_decoded: _.short_reps_decoded,
            long_reps_decoded: _.long_reps_decoded,
        };
    }

    /// Returns `true` if the LZMA End-Of-Payload Marker (`dist == 0xFFFFFFFF`) was decoded.
    pub fn endMarkerDetected(): bool {
        return _.reps[0] == LZMA_END_MARKER_DIST;
    }

    /// Returns a diagnostic snapshot of the decoder state and counters.
    pub fn stats(): LzmaDecoderStats {
        return LzmaDecoderStats {
            lc: _.lc,
            lp: _.lp,
            pb: _.pb,
            state: _.state.state,
            reps: _.reps,
            symbols_decoded: _.symbols_decoded,
            literals_decoded: _.literals_decoded,
            matches_decoded: _.matches_decoded,
            short_reps_decoded: _.short_reps_decoded,
            long_reps_decoded: _.long_reps_decoded,
            end_marker_detected: _.endMarkerDetected(),
        };
    }

    /// Returns the mutable probability slice in `dist_special` for slot index `i` (`slot - 4`).
    pub fn getDistSpecial(*_, i: usize): []u16 {
        return _.dist_special[DIST_SPECIAL_INDEX[i]..DIST_SPECIAL_END[i]];
    }

    /// Decodes symbols into `lz` until `lz.hasSpace()` becomes false or an error / EOPM occurs.
    pub fn decode(*_, lz: *LzDecoder, rc: *RangeDecoder): !void {
        try lz.repeatPending();
        while (lz.hasSpace()) {
            const pos_state: usize = ((lz.getPos() as u32) & _.pos_mask) as usize;
            const st = _.state.get();
            const is_match_bit = try rc.decodeBit(&_.is_match[st][pos_state]);
            _.symbols_decoded += 1;
            if (is_match_bit == 0) {
                try _.literal_decoder.decode(&_.state, _.reps[0], lz, rc);
                _.literals_decoded += 1;
            } else {
                const is_rep_bit = try rc.decodeBit(&_.is_rep[st]);
                let len: u32 = 0;
                if (is_rep_bit == 0) {
                    len = try _.decodeMatch(pos_state, rc);
                    _.matches_decoded += 1;
                    if (_.reps[0] == LZMA_END_MARKER_DIST) {
                        return LzmaErrorSet.InvalidData;
                    }
                } else {
                    len = try _.decodeRepMatch(pos_state, rc);
                }
                try lz.repeat(_.reps[0] as usize, len as usize);
            }
        }
        try rc.normalize();
    }

    /// Decodes a single symbol into `lz`. Returns `true` if a symbol was decoded,
    /// `false` if the End-Of-Payload Marker was encountered.
    pub fn decodeStep(*_, lz: *LzDecoder, rc: *RangeDecoder): !bool {
        if (lz.hasPending()) {
            try lz.repeatPending();
            return true;
        }
        if (!lz.hasSpace()) {
            return true;
        }
        const pos_state: usize = ((lz.getPos() as u32) & _.pos_mask) as usize;
        const st = _.state.get();
        const is_match_bit = try rc.decodeBit(&_.is_match[st][pos_state]);
        _.symbols_decoded += 1;
        if (is_match_bit == 0) {
            try _.literal_decoder.decode(&_.state, _.reps[0], lz, rc);
            _.literals_decoded += 1;
            return true;
        }
        const is_rep_bit = try rc.decodeBit(&_.is_rep[st]);
        let len: u32 = 0;
        if (is_rep_bit == 0) {
            len = try _.decodeMatch(pos_state, rc);
            _.matches_decoded += 1;
            if (_.reps[0] == LZMA_END_MARKER_DIST) {
                return false;
            }
        } else {
            len = try _.decodeRepMatch(pos_state, rc);
        }
        try lz.repeat(_.reps[0] as usize, len as usize);
        return true;
    }

    /// Decodes a new match (updating `state` and `reps[0..4]`) and returns its length.
    pub fn decodeMatch(*_, pos_state: usize, rc: *RangeDecoder): !u32 {
        _.state.updateMatch();
        _.reps[3] = _.reps[2];
        _.reps[2] = _.reps[1];
        _.reps[1] = _.reps[0];

        const len = try _.match_len_decoder.decode(pos_state, rc);
        const dist_state = getDistState(len as usize);
        const dist_slot = try rc.decodeBitTree(_.dist_slots[dist_state][0..]);

        if (dist_slot < (DIST_MODEL_START as u32)) {
            _.reps[0] = dist_slot;
        } else {
            const limit_bits: u32 = (dist_slot >> 1) - 1;
            const shift_amt: u5 = @intCast(limit_bits);
            _.reps[0] = (2 | (dist_slot & 1)) << shift_amt;
            if (dist_slot < (DIST_MODEL_END as u32)) {
                const sp_idx: usize = (dist_slot - (DIST_MODEL_START as u32)) as usize;
                const probs = _.getDistSpecial(sp_idx);
                const rev = try rc.decodeReverseBitTree(probs);
                _.reps[0] |= rev;
            } else {
                const direct_count: u32 = limit_bits - (ALIGN_BITS as u32);
                const direct_val = try rc.decodeDirectBits(direct_count);
                _.reps[0] |= direct_val << (ALIGN_BITS as u5);
                const align_val = try rc.decodeReverseBitTree(_.dist_align[0..]);
                _.reps[0] |= align_val;
            }
        }

        return len;
    }

    /// Decodes a repeated-distance match (`shortrep` or `longrep0..3`) and returns its length.
    pub fn decodeRepMatch(*_, pos_state: usize, rc: *RangeDecoder): !u32 {
        const st = _.state.get();
        const rep0_bit = try rc.decodeBit(&_.is_rep0[st]);
        if (rep0_bit == 0) {
            const rep0_long_bit = try rc.decodeBit(&_.is_rep0_long[st][pos_state]);
            if (rep0_long_bit == 0) {
                _.state.updateShortRep();
                _.short_reps_decoded += 1;
                return 1;
            }
        } else {
            let tmp: u32 = 0;
            const rep1_bit = try rc.decodeBit(&_.is_rep1[st]);
            if (rep1_bit == 0) {
                tmp = _.reps[1];
            } else {
                const rep2_bit = try rc.decodeBit(&_.is_rep2[st]);
                if (rep2_bit == 0) {
                    tmp = _.reps[2];
                } else {
                    tmp = _.reps[3];
                    _.reps[3] = _.reps[2];
                }
                _.reps[2] = _.reps[1];
            }
            _.reps[1] = _.reps[0];
            _.reps[0] = tmp;
        }

        _.state.updateLongRep();
        _.long_reps_decoded += 1;
        return _.rep_len_decoder.decode(pos_state, rc);
    }
}

/// Parsed 13-byte `.lzma` file header:
/// - Byte 0: LZMA properties byte (`(pb * 5 + lp) * 9 + lc`)
/// - Bytes 1..5: Dictionary size (little-endian `u32`)
/// - Bytes 5..13: Uncompressed size (little-endian `u64`, `0xFFFFFFFFFFFFFFFF` = unknown)
pub struct LzmaHeader {
    pub props_byte: u8,
    pub props: LzmaProps,
    pub dict_size: u32,
    pub uncompressed_size: u64,

    /// Parses a 13-byte `.lzma` header from the beginning of `input`.
    pub static fn parse(input: []const u8): !LzmaHeader {
        if (input.len < LZMA_HEADER_SIZE) {
            return LzmaErrorSet.UnexpectedEof;
        }
        const props_byte = input[0];
        const props = try decodeLzma1PropsByte(props_byte);
        let dict_size: u32 = 0;
        if (d := readU32LE(input, 1)) {
            dict_size = d;
        } else {
            return LzmaErrorSet.InvalidHeader;
        }
        if (dict_size > DICT_SIZE_MAX) {
            return LzmaErrorSet.DictSizeTooLarge;
        }
        let uncomp_size: u64 = 0;
        if (u := readU64LE(input, 5)) {
            uncomp_size = u;
        } else {
            return LzmaErrorSet.InvalidHeader;
        }
        return LzmaHeader {
            props_byte: props_byte,
            props: props,
            dict_size: dict_size,
            uncompressed_size: uncomp_size,
        };
    }

    /// Constructs an `LzmaHeader` from explicit parameters.
    pub static fn init(lc: u32, lp: u32, pb: u32, dict_size: u32, uncompressed_size: u64): !LzmaHeader {
        const props_byte = try encodeLzma1PropsByte(lc, lp, pb);
        if (dict_size > DICT_SIZE_MAX) {
            return LzmaErrorSet.DictSizeTooLarge;
        }
        return LzmaHeader {
            props_byte: props_byte,
            props: LzmaProps { lc: lc, lp: lp, pb: pb },
            dict_size: dict_size,
            uncompressed_size: uncompressed_size,
        };
    }

    /// Encodes this header into a 13-byte array.
    pub fn encode(out: *[LZMA_HEADER_SIZE]u8) {
        out[0] = _.props_byte;
        * = writeU32LE(out[0..], 1, _.dict_size);
        * = writeU64LE(out[0..], 5, _.uncompressed_size);
    }

    /// Returns `true` if the uncompressed size is unknown (`0xFFFFFFFFFFFFFFFF`).
    pub fn isSizeUnknown(): bool {
        return _.uncompressed_size == LZMA_UNKNOWN_SIZE;
    }

    /// Returns the known uncompressed size, or `null` if unknown.
    pub fn knownSize(): u64? {
        if (_.uncompressed_size == LZMA_UNKNOWN_SIZE) {
            return null;
        }
        return _.uncompressed_size;
    }

    /// Returns the estimated memory usage in KiB for this header.
    pub fn memoryUsageKb(): !u32 {
        return lzmaGetMemoryUsage(_.dict_size, _.props.lc, _.props.lp);
    }

    /// Computes the effective dictionary size given `preset_len`.
    pub fn effectiveDictSize(preset_len: usize): !u32 {
        return computeEffectiveDictSize(_.dict_size, _.uncompressed_size, preset_len);
    }

    /// Validates that the header's required memory fits within `mem_limit_kb`.
    pub fn validate(mem_limit_kb: u32): !void {
        const needed = try _.memoryUsageKb();
        if (mem_limit_kb < needed) {
            return LzmaErrorSet.OutOfMemory;
        }
    }
}

/// Configuration options for `LzmaReader`.
pub struct LzmaReaderOptions {
    pub mem_limit_kb: u32,
    pub relaxed_end_cond: bool,
    pub defer_errors: bool,
    pub preset_dict: ([]const u8)?,

    pub static fn default(): LzmaReaderOptions {
        return LzmaReaderOptions {
            mem_limit_kb: 0xFFFFFFFF,
            relaxed_end_cond: true,
            defer_errors: false,
            preset_dict: null,
        };
    }

    pub static fn withMemLimit(mem_limit_kb: u32): LzmaReaderOptions {
        return LzmaReaderOptions {
            mem_limit_kb: mem_limit_kb,
            relaxed_end_cond: true,
            defer_errors: false,
            preset_dict: null,
        };
    }

    pub static fn strict(mem_limit_kb: u32): LzmaReaderOptions {
        return LzmaReaderOptions {
            mem_limit_kb: mem_limit_kb,
            relaxed_end_cond: false,
            defer_errors: false,
            preset_dict: null,
        };
    }
}

/// Diagnostic snapshot of `LzmaReader` progress.
pub struct LzmaReaderStats {
    pub total_in: u64,
    pub total_out: u64,
    pub remaining_size: u64,
    pub end_reached: bool,
    pub end_marker_detected: bool,
    pub rc_finished_ok: bool,
    pub dict_size: usize,
}

/// Streaming `.lzma` and raw LZMA1 decompressor (`lzma_rust2::LzmaReader`).
///
/// Operates over an input byte slice, supporting incremental `read()` calls into
/// caller-provided buffers, `readExact()`, `readToEndAlloc()`, memory-limit validation,
/// preset dictionaries, and both relaxed and strict terminal range-coder checks.
pub struct LzmaReader {
    pub allocator: std.mem.Allocator,
    pub lz: LzDecoder,
    pub rc: RangeDecoder,
    pub lzma: LzmaDecoder,
    pub parsed_header: LzmaHeader?,
    pub header_bytes: usize,
    pub end_reached: bool,
    pub relaxed_end_cond: bool,
    pub defer_errors: bool,
    pub has_deferred_error: bool,
    pub deferred_error: anyerror,
    pub remaining_size: u64,
    pub total_out: u64,

    /// Creates a raw LZMA1 reader (no `.lzma` header) with explicit `(lc, lp, pb)` and `dict_size`.
    pub static fn init(
        allocator: std.mem.Allocator,
        input: []const u8,
        uncomp_size: u64,
        lc: u32,
        lp: u32,
        pb: u32,
        dict_size: u32,
        preset_dict: ([]const u8)?,
    ): !LzmaReader {
        if (lc > LC_MAX or lp > LP_MAX or pb > PB_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        let preset_len: usize = 0;
        if (p := preset_dict) {
            preset_len = p.len;
        }
        const eff_dict = try computeEffectiveDictSize(dict_size, uncomp_size, preset_len);
        const rc = try RangeDecoder.init(input);
        let lz = try LzDecoder.init(allocator, eff_dict as usize, preset_dict);
        errdefer lz.deinit();
        const lzma = try LzmaDecoder.init(allocator, lc, lp, pb);
        return LzmaReader {
            allocator: allocator,
            lz: lz,
            rc: rc,
            lzma: lzma,
            parsed_header: null,
            header_bytes: 0,
            end_reached: false,
            relaxed_end_cond: true,
            defer_errors: false,
            has_deferred_error: false,
            deferred_error: LzmaErrorSet.InvalidData,
            remaining_size: uncomp_size,
            total_out: 0,
        };
    }

    /// Creates a raw LZMA1 reader (no `.lzma` header) using an encoded properties byte.
    pub static fn initWithProps(
        allocator: std.mem.Allocator,
        input: []const u8,
        uncomp_size: u64,
        props_byte: u8,
        dict_size: u32,
        preset_dict: ([]const u8)?,
    ): !LzmaReader {
        const props = try decodeLzma1PropsByte(props_byte);
        return LzmaReader.init(
            allocator,
            input,
            uncomp_size,
            props.lc,
            props.lp,
            props.pb,
            dict_size,
            preset_dict,
        );
    }

    /// Creates a `.lzma` file-format reader, parsing the 13-byte header and enforcing `mem_limit_kb`.
    pub static fn initMemLimit(
        allocator: std.mem.Allocator,
        input: []const u8,
        mem_limit_kb: u32,
        preset_dict: ([]const u8)?,
    ): !LzmaReader {
        const hdr = try LzmaHeader.parse(input);
        try hdr.validate(mem_limit_kb);
        let reader = try LzmaReader.init(
            allocator,
            input[LZMA_HEADER_SIZE..],
            hdr.uncompressed_size,
            hdr.props.lc,
            hdr.props.lp,
            hdr.props.pb,
            hdr.dict_size,
            preset_dict,
        );
        reader.parsed_header = hdr;
        reader.header_bytes = LZMA_HEADER_SIZE;
        return reader;
    }

    /// Creates a `.lzma` file-format reader with full `LzmaReaderOptions`.
    pub static fn initWithOptions(
        allocator: std.mem.Allocator,
        input: []const u8,
        opts: LzmaReaderOptions,
    ): !LzmaReader {
        let reader = try LzmaReader.initMemLimit(
            allocator,
            input,
            opts.mem_limit_kb,
            opts.preset_dict,
        );
        reader.relaxed_end_cond = opts.relaxed_end_cond;
        reader.defer_errors = opts.defer_errors;
        return reader;
    }

    /// Releases the dictionary and LZMA probability tables.
    pub fn deinit(*_) {
        _.lzma.deinit();
        _.lz.deinit();
    }

    /// Controls whether a known-size stream may stop without `rc.code == 0`.
    pub fn setRelaxedEndCondition(*_, relaxed: bool) {
        _.relaxed_end_cond = relaxed;
    }

    /// Controls whether errors encountered after producing output are deferred to the next `read()`.
    pub fn setDeferErrors(*_, defer_err: bool) {
        _.defer_errors = defer_err;
    }

    /// Returns `true` if the end of the LZMA stream has been reached.
    pub fn isEndReached(): bool {
        return _.end_reached;
    }

    /// Returns the remaining uncompressed bytes expected (`LZMA_UNKNOWN_SIZE` if unknown).
    pub fn remainingUncompressed(): u64 {
        return _.remaining_size;
    }

    /// Returns the total compressed input bytes consumed (including header if present).
    pub fn totalIn(): u64 {
        return (_.header_bytes + _.rc.pos) as u64;
    }

    /// Returns the total uncompressed output bytes produced.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Returns the slice of input bytes not yet consumed by the range decoder.
    pub fn unusedInput(): []const u8 {
        if (_.rc.pos >= _.rc.end) {
            return _.rc.buf[_.rc.end.._.rc.end];
        }
        return _.rc.buf[_.rc.pos.._.rc.end];
    }

    /// Returns the parsed `.lzma` header if initialized via `initMemLimit` / `initWithOptions`.
    pub fn header(): LzmaHeader? {
        return _.parsed_header;
    }

    /// Returns a diagnostic snapshot of the reader.
    pub fn stats(): LzmaReaderStats {
        return LzmaReaderStats {
            total_in: _.totalIn(),
            total_out: _.total_out,
            remaining_size: _.remaining_size,
            end_reached: _.end_reached,
            end_marker_detected: _.lzma.endMarkerDetected(),
            rc_finished_ok: _.rc.isFinishedOk(),
            dict_size: _.lz.getDictSize(),
        };
    }

    /// Validates end-of-stream conditions after `end_reached` becomes true.
    pub fn validateEndCondition(*_): !void {
        if (_.lz.hasPending()) {
            return LzmaErrorSet.InvalidData;
        }
        if (_.relaxed_end_cond or _.rc.isFinishedOk()) {
            return;
        }

        // Known-size streams may optionally carry an end-of-payload marker.
        // Decode at most one additional symbol: only EOPM with rc.code == 0 is valid.
        try _.lz.setLimit(1);
        _.lzma.decode(&_.lz, &_.rc) catch |e| {
            if (_.lzma.endMarkerDetected()) {
                try _.rc.normalize();
                if (_.rc.isFinishedOk()) {
                    return;
                }
                return LzmaErrorSet.InvalidData;
            }
            return e;
        };
        return LzmaErrorSet.InvalidData;
    }

    /// Decompresses up to `buf.len` bytes into `buf` and returns the number of bytes written.
    /// Returns `0` when the end of stream has been reached.
    pub fn read(*_, buf: []u8): !usize {
        if (buf.len == 0) {
            return 0;
        }
        if (_.has_deferred_error) {
            _.has_deferred_error = false;
            return _.deferred_error;
        }
        if (_.end_reached) {
            return 0;
        }

        try _.lz.ensureCapacity();

        let size: usize = 0;
        let len: usize = buf.len;
        let off: usize = 0;
        const max_known: u64 = 0x7FFFFFFFFFFFFFFF;

        while (len > 0) {
            let copy_size_max: usize = len;
            if (_.remaining_size <= max_known and _.remaining_size < (len as u64)) {
                copy_size_max = @intCast(_.remaining_size);
            }
            if (copy_size_max == 0) {
                _.end_reached = true;
                try _.validateEndCondition();
                return size;
            }

            try _.lz.setLimit(copy_size_max);

            let has_decode_err: bool = false;
            let decode_err: anyerror = LzmaErrorSet.InvalidData;

            _.lzma.decode(&_.lz, &_.rc) catch |e| {
                if (_.remaining_size == LZMA_UNKNOWN_SIZE and _.lzma.endMarkerDetected()) {
                    _.end_reached = true;
                    _.rc.normalize() catch |ne| {
                        has_decode_err = true;
                        decode_err = ne;
                    };
                } else {
                    has_decode_err = true;
                    decode_err = e;
                }
            };

            const copied_size = try _.lz.flush(buf, off);
            off += copied_size;
            len -= copied_size;
            size += copied_size;
            _.total_out += copied_size as u64;

            if (has_decode_err) {
                if (_.defer_errors and size != 0) {
                    _.has_deferred_error = true;
                    _.deferred_error = decode_err;
                    return size;
                }
                return decode_err;
            }

            if (_.remaining_size <= max_known) {
                if (_.remaining_size >= (copied_size as u64)) {
                    _.remaining_size -= copied_size as u64;
                } else {
                    _.remaining_size = 0;
                }
                if (_.remaining_size == 0) {
                    _.end_reached = true;
                }
            }

            if (_.end_reached) {
                _.validateEndCondition() catch |ve| {
                    if (_.defer_errors and size != 0) {
                        _.has_deferred_error = true;
                        _.deferred_error = ve;
                        return size;
                    }
                    return ve;
                };
                return size;
            }
        }

        return size;
    }

    /// Reads exactly `buf.len` decompressed bytes into `buf`, failing with `UnexpectedEof` if short.
    pub fn readExact(*_, buf: []u8): !void {
        let filled: usize = 0;
        while (filled < buf.len) {
            const n = try _.read(buf[filled..]);
            if (n == 0) {
                return LzmaErrorSet.UnexpectedEof;
            }
            filled += n;
        }
    }

    /// Decompresses all remaining bytes into `list` using `list_alloc` and returns bytes appended.
    pub fn readToList(
        *_,
        list: *std.ArrayList(u8),
        list_alloc: std.mem.Allocator,
    ): !usize {
        let scratch: [4096]u8 = [0; 4096];
        let total_read: usize = 0;
        while (true) {
            const n = try _.read(scratch[0..]);
            if (n == 0) break;
            list.appendSlice(list_alloc, scratch[0..n]) catch return LzmaErrorSet.OutOfMemory;
            total_read += n;
        }
        return total_read;
    }

    /// Decompresses all remaining bytes into a newly allocated owned slice.
    pub fn readToEndAlloc(*_, allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        if (_.remaining_size <= 16 * 1024 * 1024) {
            out.ensureTotalCapacity(allocator, @intCast(_.remaining_size)) catch return LzmaErrorSet.OutOfMemory;
        }
        * = try _.readToList(&out, allocator);
        return out.toOwnedSlice(allocator) catch return LzmaErrorSet.OutOfMemory;
    }
}

/// Action passed to sans-I/O stream decoders (`lzma_rust2::Action`).
pub enum LzmaAction: u8 {
    Run = 0,
    Finish = 1,
}

/// Status returned by sans-I/O stream decoders (`lzma_rust2::Status`).
pub enum LzmaStatus: u8 {
    Ok = 0,
    StreamEnd = 1,
    MemLimitExceeded = 2,
}

/// Result of a single sans-I/O `process()` call (`lzma_rust2::StreamResult`).
pub struct LzmaStreamResult {
    pub bytes_consumed: usize,
    pub bytes_produced: usize,
    pub status: LzmaStatus,

    pub static fn ok(consumed: usize, produced: usize): LzmaStreamResult {
        return LzmaStreamResult {
            bytes_consumed: consumed,
            bytes_produced: produced,
            status: LzmaStatus.Ok,
        };
    }

    pub static fn streamEnd(consumed: usize, produced: usize): LzmaStreamResult {
        return LzmaStreamResult {
            bytes_consumed: consumed,
            bytes_produced: produced,
            status: LzmaStatus.StreamEnd,
        };
    }
}

/// Internal state machine phases for `LzmaStream`.
pub enum LzmaStreamPhase: u8 {
    Header = 0,
    Accumulate = 1,
    DrainOutput = 2,
    Finished = 3,
    Failed = 4,
}

/// Sans-I/O incremental `.lzma` stream decoder (`lzma_rust2::LzmaStream`).
///
/// Accepts arbitrarily chunked compressed input via `process(input, output, action)`.
/// Parses the 13-byte `.lzma` header incrementally, checks memory limits before allocating,
/// decodes the payload, and drains output in caller-sized chunks.
pub struct LzmaStream {
    pub allocator: std.mem.Allocator,
    pub phase: LzmaStreamPhase,
    pub is_raw: bool,
    pub mem_limit_kb: u32,
    pub relaxed_end_cond: bool,
    pub header_buf: [LZMA_HEADER_SIZE]u8,
    pub header_filled: usize,
    pub parsed_header: LzmaHeader?,
    pub raw_props_byte: u8,
    pub raw_dict_size: u32,
    pub raw_uncomp_size: u64,
    pub input_accum: std.ArrayList(u8),
    pub output_buf: std.ArrayList(u8),
    pub output_pos: usize,
    pub total_in: u64,
    pub total_out: u64,

    /// Creates a new `.lzma` sans-I/O stream decoder with memory limit `mem_limit_kb`.
    pub static fn init(allocator: std.mem.Allocator, mem_limit_kb: u32): LzmaStream {
        return LzmaStream {
            allocator: allocator,
            phase: LzmaStreamPhase.Header,
            is_raw: false,
            mem_limit_kb: mem_limit_kb,
            relaxed_end_cond: true,
            header_buf: [0; LZMA_HEADER_SIZE],
            header_filled: 0,
            parsed_header: null,
            raw_props_byte: 0,
            raw_dict_size: 0,
            raw_uncomp_size: LZMA_UNKNOWN_SIZE,
            input_accum: .empty,
            output_buf: .empty,
            output_pos: 0,
            total_in: 0,
            total_out: 0,
        };
    }

    /// Creates a raw LZMA1 sans-I/O stream decoder (no 13-byte header).
    pub static fn initRaw(
        allocator: std.mem.Allocator,
        uncomp_size: u64,
        props_byte: u8,
        dict_size: u32,
    ): !LzmaStream {
        * = try decodeLzma1PropsByte(props_byte);
        * = try normalizeDictSize(dict_size);
        return LzmaStream {
            allocator: allocator,
            phase: LzmaStreamPhase.Accumulate,
            is_raw: true,
            mem_limit_kb: 0xFFFFFFFF,
            relaxed_end_cond: true,
            header_buf: [0; LZMA_HEADER_SIZE],
            header_filled: LZMA_HEADER_SIZE,
            parsed_header: null,
            raw_props_byte: props_byte,
            raw_dict_size: dict_size,
            raw_uncomp_size: uncomp_size,
            input_accum: .empty,
            output_buf: .empty,
            output_pos: 0,
            total_in: 0,
            total_out: 0,
        };
    }

    /// Releases internal accumulation and output buffers.
    pub fn deinit(*_) {
        _.input_accum.deinit(_.allocator);
        _.output_buf.deinit(_.allocator);
    }

    /// Returns `true` if the stream has finished decoding and draining all output.
    pub fn isFinished(): bool {
        return _.phase == LzmaStreamPhase.Finished;
    }

    /// Returns `true` if decoded output bytes are waiting to be drained.
    pub fn hasOutput(): bool {
        return _.output_pos < _.output_buf.items.len;
    }

    /// Returns total input bytes consumed across all `process()` calls.
    pub fn totalIn(): u64 {
        return _.total_in;
    }

    /// Returns total output bytes produced across all `process()` calls.
    pub fn totalOut(): u64 {
        return _.total_out;
    }

    /// Returns the configured memory limit in KiB.
    pub fn memLimit(): u32 {
        return _.mem_limit_kb;
    }

    /// Updates the memory limit in KiB.
    pub fn setMemLimit(*_, limit_kb: u32) {
        _.mem_limit_kb = limit_kb;
    }

    /// Controls relaxed vs strict range-coder end validation.
    pub fn setRelaxedEndCondition(*_, relaxed: bool) {
        _.relaxed_end_cond = relaxed;
    }

    /// Returns the parsed `.lzma` header if header parsing has completed.
    pub fn header(): LzmaHeader? {
        return _.parsed_header;
    }

    /// Feeds `input` and drains decoded bytes into `output`.
    pub fn process(
        *_,
        input: []const u8,
        output: []u8,
        action: LzmaAction,
    ): !LzmaStreamResult {
        if (_.phase == LzmaStreamPhase.Failed) {
            return LzmaErrorSet.InvalidData;
        }
        if (_.phase == LzmaStreamPhase.Finished) {
            return LzmaStreamResult.streamEnd(0, 0);
        }

        let in_pos: usize = 0;
        let out_pos: usize = 0;

        // Phase 1: Parse 13-byte .lzma header if needed.
        if (_.phase == LzmaStreamPhase.Header) {
            const need = LZMA_HEADER_SIZE - _.header_filled;
            const avail = input.len - in_pos;
            const take: usize = if (need < avail) need else avail;
            if (take > 0) {
                @memcpy(_.header_buf[_.header_filled.._.header_filled + take], input[in_pos..in_pos + take]);
                _.header_filled += take;
                in_pos += take;
                _.total_in += take as u64;
            }
            if (_.header_filled < LZMA_HEADER_SIZE) {
                if (action == LzmaAction.Finish) {
                    _.phase = LzmaStreamPhase.Failed;
                    return LzmaErrorSet.UnexpectedEof;
                }
                return LzmaStreamResult.ok(in_pos, 0);
            }
            const hdr = LzmaHeader.parse(_.header_buf[0..]) catch |e| {
                _.phase = LzmaStreamPhase.Failed;
                return e;
            };
            hdr.validate(_.mem_limit_kb) catch |e| {
                return e;
            };
            _.parsed_header = hdr;
            _.phase = LzmaStreamPhase.Accumulate;
        }

        // Phase 2: Accumulate compressed payload bytes until Finish.
        if (_.phase == LzmaStreamPhase.Accumulate) {
            if (in_pos < input.len) {
                _.input_accum.appendSlice(_.allocator, input[in_pos..]) catch return LzmaErrorSet.OutOfMemory;
                const taken = input.len - in_pos;
                in_pos = input.len;
                _.total_in += taken as u64;
            }
            if (action == LzmaAction.Run) {
                return LzmaStreamResult.ok(in_pos, 0);
            }
            // Action::Finish — decode accumulated payload.
            if (_.is_raw) {
                let reader = LzmaReader.initWithProps(
                    _.allocator,
                    _.input_accum.items,
                    _.raw_uncomp_size,
                    _.raw_props_byte,
                    _.raw_dict_size,
                    null,
                ) catch |e| {
                    _.phase = LzmaStreamPhase.Failed;
                    return e;
                };
                defer reader.deinit();
                reader.setRelaxedEndCondition(_.relaxed_end_cond);
                * = reader.readToList(&_.output_buf, _.allocator) catch |e| {
                    _.phase = LzmaStreamPhase.Failed;
                    return e;
                };
            } else {
                const hdr = _.parsed_header.?;
                let reader = LzmaReader.init(
                    _.allocator,
                    _.input_accum.items,
                    hdr.uncompressed_size,
                    hdr.props.lc,
                    hdr.props.lp,
                    hdr.props.pb,
                    hdr.dict_size,
                    null,
                ) catch |e| {
                    _.phase = LzmaStreamPhase.Failed;
                    return e;
                };
                defer reader.deinit();
                reader.setRelaxedEndCondition(_.relaxed_end_cond);
                * = reader.readToList(&_.output_buf, _.allocator) catch |e| {
                    _.phase = LzmaStreamPhase.Failed;
                    return e;
                };
            }
            _.phase = LzmaStreamPhase.DrainOutput;
        }

        // Phase 3: Drain decoded output into caller's output slice.
        if (_.phase == LzmaStreamPhase.DrainOutput) {
            const rem = _.output_buf.items.len - _.output_pos;
            const take: usize = if (rem < output.len) rem else output.len;
            if (take > 0) {
                @memcpy(output[0..take], _.output_buf.items[_.output_pos.._.output_pos + take]);
                _.output_pos += take;
                out_pos += take;
                _.total_out += take as u64;
            }
            if (_.output_pos >= _.output_buf.items.len) {
                _.phase = LzmaStreamPhase.Finished;
                return LzmaStreamResult.streamEnd(in_pos, out_pos);
            }
            return LzmaStreamResult.ok(in_pos, out_pos);
        }

        return LzmaStreamResult.streamEnd(in_pos, out_pos);
    }
}

/// One-shot `.lzma` file-format decompression into a newly allocated slice.
pub fn decodeLzmaAlloc(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let reader = try LzmaReader.initMemLimit(allocator, input, 0xFFFFFFFF, null);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot `.lzma` file-format decompression with a memory limit (KiB) and optional preset dictionary.
pub fn decodeLzmaMemLimitAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    mem_limit_kb: u32,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try LzmaReader.initMemLimit(allocator, input, mem_limit_kb, preset_dict);
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot raw LZMA1 decompression (no `.lzma` header) with explicit `(lc, lp, pb)` and `dict_size`.
pub fn decodeLzmaRawAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    uncomp_size: u64,
    lc: u32,
    lp: u32,
    pb: u32,
    dict_size: u32,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try LzmaReader.init(
        allocator,
        input,
        uncomp_size,
        lc,
        lp,
        pb,
        dict_size,
        preset_dict,
    );
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// One-shot raw LZMA1 decompression (no `.lzma` header) using an encoded properties byte.
pub fn decodeLzmaWithPropsAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    uncomp_size: u64,
    props_byte: u8,
    dict_size: u32,
    preset_dict: ([]const u8)?,
): ![]u8 {
    let reader = try LzmaReader.initWithProps(
        allocator,
        input,
        uncomp_size,
        props_byte,
        dict_size,
        preset_dict,
    );
    defer reader.deinit();
    return reader.readToEndAlloc(allocator);
}

/// Decompresses a `.lzma` stream directly into a caller-supplied output slice `out`.
/// Returns the number of bytes written, or `BufferTooSmall` if output exceeds `out.len`.
pub fn decodeLzmaIntoSlice(
    allocator: std.mem.Allocator,
    input: []const u8,
    out: []u8,
): !usize {
    let reader = try LzmaReader.initMemLimit(allocator, input, 0xFFFFFFFF, null);
    defer reader.deinit();
    let written: usize = 0;
    while (written < out.len) {
        const n = try reader.read(out[written..]);
        if (n == 0) {
            return written;
        }
        written += n;
    }
    // Check if there is still more output beyond `out.len`.
    let extra: [1]u8 = [0; 1];
    const more = try reader.read(extra[0..]);
    if (more > 0) {
        return LzmaErrorSet.BufferTooSmall;
    }
    return written;
}

export {
    LOW_SYMBOLS,
    MID_SYMBOLS,
    HIGH_SYMBOLS,
    LZMA_HEADER_SIZE,
    LZMA_END_MARKER_DIST,
    LZMA_UNKNOWN_SIZE,
    LZMA_PROPS_BYTE_MAX,
    RC_INIT_SIZE,
    IN_REQUIRED,
    CARRY_CAP,
    DRAIN_SIZE_MAX,
    PASS_OUTPUT_MAX,
    DIST_SPECIAL_LEN,
    DIST_SPECIAL_INDEX,
    DIST_SPECIAL_END,
    lzmaProbabilityModelSize,
    lzmaGetMemoryUsage,
    lzmaGetMemoryUsageByProps,
    lzmaSpeculationMemoryUsage,
    decodeLzma1PropsByte,
    encodeLzma1PropsByte,
    LengthDecoder,
    LiteralSubdecoder,
    LiteralDecoder,
    LzmaDecoderStats,
    LzmaDecoder,
    LzmaHeader,
    LzmaReaderOptions,
    LzmaReaderStats,
    LzmaReader,
    LzmaAction,
    LzmaStatus,
    LzmaStreamResult,
    LzmaStreamPhase,
    LzmaStream,
    decodeLzmaAlloc,
    decodeLzmaMemLimitAlloc,
    decodeLzmaRawAlloc,
    decodeLzmaWithPropsAlloc,
    decodeLzmaIntoSlice,
};
