// lzma-rust2/src/lzma_encoder.cp
// LZMA1 encoder (Fast & Normal DP optimal parsing modes), probability models,
// length & literal encoders, LzmaOptions presets 0..9, and LzmaWriter matching
// crates.io/lzma-rust2@0.26.0 (src/enc/{encoder,encoder_fast,encoder_normal,lzma_writer}.rs).

const std = @import("std");
import { writeU32LE, writeU64LE } from "cap:bin";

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
    FULL_DISTANCES,
    ALIGN_BITS,
    ALIGN_SIZE,
    ALIGN_MASK,
    REPS,
    LC_MAX,
    LP_MAX,
    PB_MAX,
    DICT_SIZE_MIN,
    DEFAULT_DICT_SIZE,
    PROB_INIT,
    State,
    getDistState,
    initProbs,
} from "./state.cp";
import {
    RangeEncoder,
    getBitPrice,
    getBitTreePrice,
    getReverseBitTreePrice,
    getDirectBitsPrice,
} from "./range_coder.cp";
import {
    MatchFinderMode,
    Matches,
    LzEncoder,
    getBufSize,
} from "./lz_encoder.cp";

// ============================================================================
// Constants & Preset Tables
// ============================================================================

/// Number of low-range length symbols (0..7 => lengths 2..9).
pub const LOW_SYMBOLS: usize = 1 << 3;

/// Number of mid-range length symbols (0..7 => lengths 10..17).
pub const MID_SYMBOLS: usize = 1 << 3;

/// Number of high-range length symbols (0..255 => lengths 18..273).
pub const HIGH_SYMBOLS: usize = 1 << 8;

/// Maximum uncompressed bytes per LZMA2 compressed chunk before flushing.
pub const LZMA2_UNCOMPRESSED_LIMIT: u32 = (2 << 20) - @as(u32, @intCast(MATCH_LEN_MAX));

/// Maximum pending compressed bytes per LZMA2 chunk before flushing.
pub const LZMA2_COMPRESSED_LIMIT: usize = (64 << 10) - 26;

/// Interval (in matches) between distance price table refreshes.
const DIST_PRICE_UPDATE_INTERVAL: i32 = @intCast(FULL_DISTANCES);

/// Interval (in large-distance matches) between align price table refreshes.
const ALIGN_PRICE_UPDATE_INTERVAL: i32 = @intCast(ALIGN_SIZE);

/// Interval (in length symbols) between length price table refreshes.
const PRICE_UPDATE_INTERVAL: i32 = 32;

/// Number of DP optimal-parsing slots in `Normal` mode.
pub const OPTS_COUNT: usize = 4096;

/// Extra lookbehind bytes required by `Fast` mode.
pub const FAST_EXTRA_SIZE_BEFORE: u32 = 1;

/// Extra lookahead bytes required by `Fast` mode.
pub const FAST_EXTRA_SIZE_AFTER: u32 = @as(u32, @intCast(MATCH_LEN_MAX)) - 1;

/// Extra lookbehind bytes required by `Normal` mode.
pub const NORMAL_EXTRA_SIZE_BEFORE: u32 = @intCast(OPTS_COUNT);

/// Extra lookahead bytes required by `Normal` mode.
pub const NORMAL_EXTRA_SIZE_AFTER: u32 = @intCast(OPTS_COUNT);

/// Sentinel cost representing an unreachable DP state (`1 << 30`).
pub const OPTIMUM_INFINITY_PRICE: u32 = 1 << 30;

/// Start offsets for the 10 special distance reverse-bit-tree slices in `dist_special[124]`.
const DIST_SPECIAL_INDEX: [10]usize = [0, 2, 4, 8, 12, 20, 28, 44, 60, 92];

/// End offsets for the 10 special distance reverse-bit-tree slices in `dist_special[124]`.
const DIST_SPECIAL_END: [10]usize = [2, 4, 8, 12, 20, 28, 44, 60, 92, 124];

/// Upstream `LzmaOptions::PRESET_TO_DICT_SIZE` table for presets `0..=9`.
pub const PRESET_DICT_SIZES: [10]u32 = [
    1 << 18, // Preset 0: 256 KiB
    1 << 20, // Preset 1: 1 MiB
    1 << 21, // Preset 2: 2 MiB
    1 << 22, // Preset 3: 4 MiB
    1 << 22, // Preset 4: 4 MiB
    1 << 23, // Preset 5: 8 MiB
    1 << 23, // Preset 6: 8 MiB
    1 << 24, // Preset 7: 16 MiB
    1 << 25, // Preset 8: 32 MiB
    1 << 26, // Preset 9: 64 MiB
];

/// Upstream `LzmaOptions::PRESET_TO_DEPTH_LIMIT` table for fast presets `0..=3`.
pub const PRESET_DEPTH_LIMITS: [4]i32 = [4, 8, 24, 48];

/// Default LZMA literal context bits (`lc = 3`).
pub const LC_DEFAULT: u32 = 3;

/// Default LZMA literal position bits (`lp = 0`).
pub const LP_DEFAULT: u32 = 0;

/// Default LZMA position bits (`pb = 2`).
pub const PB_DEFAULT: u32 = 2;

/// Minimum supported `nice_len` parameter.
pub const NICE_LEN_MIN: u32 = 8;

/// Maximum supported `nice_len` parameter.
pub const NICE_LEN_MAX: u32 = 273;

/// Size of the standard `.lzma` alone header in bytes (`1 + 4 + 8`).
pub const LZMA_HEADER_SIZE: usize = 13;

/// Unknown uncompressed size sentinel stored in `.lzma` headers (`u64::MAX`).
pub const LZMA_UNKNOWN_SIZE: u64 = 0xFFFFFFFFFFFFFFFF;

// ============================================================================
// EncodeMode & LzmaOptions
// ============================================================================

/// Encoding strategy (`lzma_rust2::EncodeMode`).
pub enum EncodeMode: u8 {
    /// Greedy/lazy heuristic encoder (presets 0..=3).
    Fast = 0,
    /// Dynamic-programming optimal parser (presets 4..=9).
    Normal = 1,

    /// Returns the extra lookbehind bytes needed by this mode.
    pub fn extraSizeBefore(): u32 {
        return switch (_) {
            EncodeMode.Fast => FAST_EXTRA_SIZE_BEFORE,
            EncodeMode.Normal => NORMAL_EXTRA_SIZE_BEFORE,
        };
    }

    /// Returns the extra lookahead bytes needed by this mode.
    pub fn extraSizeAfter(): u32 {
        return switch (_) {
            EncodeMode.Fast => FAST_EXTRA_SIZE_AFTER,
            EncodeMode.Normal => NORMAL_EXTRA_SIZE_AFTER,
        };
    }

    /// Returns the canonical lowercase name of the mode.
    pub fn name(): []const u8 {
        return switch (_) {
            EncodeMode.Fast => "fast",
            EncodeMode.Normal => "normal",
        };
    }
}

/// Configuration for LZMA / LZMA2 / MicroLZMA encoding (`lzma_rust2::LzmaOptions`).
pub struct LzmaOptions {
    pub dict_size: u32,
    pub lc: u32,
    pub lp: u32,
    pub pb: u32,
    pub mode: EncodeMode,
    pub nice_len: u32,
    pub mf: MatchFinderMode,
    pub depth_limit: i32,
    pub preset_dict: ([]const u8)?,

    /// Returns default options equivalent to preset 6.
    pub static fn defaultOptions(): LzmaOptions {
        return LzmaOptions.withPreset(6);
    }

    /// Creates custom LZMA options with explicit parameters.
    pub static fn init(
        dict_size: u32,
        lc: u32,
        lp: u32,
        pb: u32,
        mode: EncodeMode,
        nice_len: u32,
        mf: MatchFinderMode,
        depth_limit: i32,
    ): LzmaOptions {
        return LzmaOptions {
            dict_size: dict_size,
            lc: lc,
            lp: lp,
            pb: pb,
            mode: mode,
            nice_len: nice_len,
            mf: mf,
            depth_limit: depth_limit,
            preset_dict: null,
        };
    }

    /// Creates LZMA options initialized from an XZ/LZMA preset level (`0..=9`).
    pub static fn withPreset(preset: u32): LzmaOptions {
        let opt = LzmaOptions {
            dict_size: DEFAULT_DICT_SIZE,
            lc: LC_DEFAULT,
            lp: LP_DEFAULT,
            pb: PB_DEFAULT,
            mode: EncodeMode.Normal,
            nice_len: 64,
            mf: MatchFinderMode.Bt4,
            depth_limit: 0,
            preset_dict: null,
        };
        opt.setPreset(preset);
        return opt;
    }

    /// Applies an XZ/LZMA preset level (`0..=9`, clamped at 9).
    pub fn setPreset(*_, preset: u32) {
        const p: u32 = if (preset > 9) 9 else preset;
        const idx: usize = @intCast(p);
        _.lc = LC_DEFAULT;
        _.lp = LP_DEFAULT;
        _.pb = PB_DEFAULT;
        _.dict_size = PRESET_DICT_SIZES[idx];

        if (p <= 3) {
            _.mode = EncodeMode.Fast;
            _.mf = MatchFinderMode.Hc4;
            _.nice_len = if (p <= 1) 128 else NICE_LEN_MAX;
            _.depth_limit = PRESET_DEPTH_LIMITS[idx];
        } else {
            _.mode = EncodeMode.Normal;
            _.mf = MatchFinderMode.Bt4;
            if (p == 4) {
                _.nice_len = 16;
            } else if (p == 5) {
                _.nice_len = 32;
            } else {
                _.nice_len = 64;
            }
            _.depth_limit = 0;
        }
    }

    /// Encodes `(lc, lp, pb)` into the standard 1-byte LZMA properties byte.
    pub fn getProps(): u8 {
        return @intCast((_.pb * 5 + _.lp) * 9 + _.lc);
    }

    /// Validates all option ranges against LZMA encoder invariants.
    pub fn validate(): !void {
        if (_.lc > LC_MAX or _.lp > LP_MAX or _.pb > PB_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        if (_.nice_len < NICE_LEN_MIN or _.nice_len > NICE_LEN_MAX) {
            return LzmaErrorSet.InvalidInput;
        }
        if (_.depth_limit < 0) {
            return LzmaErrorSet.InvalidInput;
        }
        if (_.dict_size < DICT_SIZE_MIN or _.dict_size > _.mf.maxDictSize()) {
            return LzmaErrorSet.InvalidInput;
        }
        const buf_sz: u32 = getBufSize(
            _.dict_size,
            _.mode.extraSizeBefore(),
            _.mode.extraSizeAfter(),
            @intCast(MATCH_LEN_MAX),
        );
        if (buf_sz > 0x7FFFFFFF) {
            return LzmaErrorSet.DictSizeTooLarge;
        }
    }

    /// Returns the estimated total encoder memory usage in KiB.
    pub fn getMemoryUsage(): u32 {
        const extra_before: u32 = if (_.dict_size < (64 << 10)) (64 << 10) - _.dict_size else 0;
        const enc_mem: u32 = LzmaEncoder.getMemUsage(
            _.mode,
            _.lc,
            _.lp,
            _.dict_size,
            extra_before,
            _.mf,
        );
        return enc_mem +| 70;
    }
}

// ============================================================================
// RangeEncoderCheckpoint (Rollback Snapshot for MicroLZMA / Limit Encoding)
// ============================================================================

/// Lightweight snapshot of `RangeEncoder` state enabling exact rollback when a
/// size-limited stream (e.g. MicroLZMA) exceeds its output budget.
pub struct RangeEncoderCheckpoint {
    pub out_len: usize,
    pub low: u64,
    pub range: u32,
    pub cache_size: u64,
    pub cache: u8,

    /// Captures the current state of `rc`.
    pub static fn capture(rc: *const RangeEncoder): RangeEncoderCheckpoint {
        return RangeEncoderCheckpoint {
            out_len: rc.out.items.len,
            low: rc.low,
            range: rc.range,
            cache_size: rc.cache_size,
            cache: rc.cache,
        };
    }

    /// Restores `rc` to this checkpoint, discarding any appended output bytes.
    pub fn restore(rc: *RangeEncoder) {
        rc.out.shrinkRetainingCapacity(_.out_len);
        rc.low = _.low;
        rc.range = _.range;
        rc.cache_size = _.cache_size;
        rc.cache = _.cache;
    }
}

// ============================================================================
// LzmaCoder (Core Probability Tables)
// ============================================================================

/// Core LZMA adaptive probability tables and repeat-distance history
/// (`lzma_rust2::LzmaCoder`).
pub struct LzmaCoder {
    pub pos_mask: u32,
    pub reps: [REPS]i32,
    pub state: State,
    pub is_match: [STATES][POS_STATES_MAX]u16,
    pub is_rep: [STATES]u16,
    pub is_rep0: [STATES]u16,
    pub is_rep1: [STATES]u16,
    pub is_rep2: [STATES]u16,
    pub is_rep0_long: [STATES][POS_STATES_MAX]u16,
    pub dist_slots: [DIST_STATES][DIST_SLOTS]u16,
    pub dist_special: [124]u16,
    pub dist_align: [ALIGN_SIZE]u16,

    /// Initializes an `LzmaCoder` for `pb` position bits with all probabilities set to `PROB_INIT`.
    pub static fn init(pb: u32): LzmaCoder {
        const pb_shift: u5 = @intCast(pb);
        let c = LzmaCoder {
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
            dist_special: [PROB_INIT; 124],
            dist_align: [PROB_INIT; ALIGN_SIZE],
        };
        c.reset();
        return c;
    }

    /// Resets repeat distances, 12-state FSM, and every probability entry to `PROB_INIT`.
    pub fn reset(*_) {
        _.reps = [0; REPS];
        _.state.reset();
        let s: usize = 0;
        while (s < STATES) {
            initProbs(&_.is_match[s]);
            initProbs(&_.is_rep0_long[s]);
            s += 1;
        }
        initProbs(&_.is_rep);
        initProbs(&_.is_rep0);
        initProbs(&_.is_rep1);
        initProbs(&_.is_rep2);

        let d: usize = 0;
        while (d < DIST_STATES) {
            initProbs(&_.dist_slots[d]);
            d += 1;
        }
        initProbs(&_.dist_special);
        initProbs(&_.dist_align);
    }

    /// Returns the mutable reverse-bit-tree slice for special distance slot `idx` (`0..9`).
    pub fn getDistSpecial(*_, idx: usize): []u16 {
        return _.dist_special[DIST_SPECIAL_INDEX[idx]..DIST_SPECIAL_END[idx]];
    }

    /// Returns the read-only reverse-bit-tree slice for special distance slot `idx` (`0..9`).
    pub fn getDistSpecialConst(*_, idx: usize): []const u16 {
        return _.dist_special[DIST_SPECIAL_INDEX[idx]..DIST_SPECIAL_END[idx]];
    }
}

// ============================================================================
// LengthEncoder
// ============================================================================

/// Adaptive match/rep length encoder with cached bit-price tables
/// (`lzma_rust2::enc::encoder::LengthEncoder`).
pub struct LengthEncoder {
    pub allocator: std.mem.Allocator,
    pub choice: [2]u16,
    pub low: [POS_STATES_MAX][LOW_SYMBOLS]u16,
    pub mid: [POS_STATES_MAX][MID_SYMBOLS]u16,
    pub high: [HIGH_SYMBOLS]u16,
    pub counters: []i32,
    pub prices: []u32,
    pub pos_states: usize,
    pub len_symbols: usize,

    /// Allocates and initializes a `LengthEncoder` for `pb` position bits and `nice_len`.
    pub static fn init(
        allocator: std.mem.Allocator,
        pb: u32,
        nice_len: usize,
    ): !LengthEncoder {
        const pb_shift: u6 = @intCast(pb);
        const pos_states: usize = @as(usize, 1) << pb_shift;
        const min_syms: usize = LOW_SYMBOLS + MID_SYMBOLS;
        const raw_syms: usize = if (nice_len >= MATCH_LEN_MIN)
            nice_len - MATCH_LEN_MIN + 1
        else
            min_syms;
        const len_symbols: usize = if (raw_syms > min_syms) raw_syms else min_syms;

        const counters = try allocator.alloc(i32, pos_states);
        errdefer allocator.free(counters);
        const prices = try allocator.alloc(u32, pos_states * len_symbols);
        errdefer allocator.free(prices);

        @memset(counters, 0);
        @memset(prices, 0);

        let le = LengthEncoder {
            allocator: allocator,
            choice: [PROB_INIT; 2],
            low: [[PROB_INIT; LOW_SYMBOLS]; POS_STATES_MAX],
            mid: [[PROB_INIT; MID_SYMBOLS]; POS_STATES_MAX],
            high: [PROB_INIT; HIGH_SYMBOLS],
            counters: counters,
            prices: prices,
            pos_states: pos_states,
            len_symbols: len_symbols,
        };
        le.reset();
        return le;
    }

    /// Releases the price and counter arrays.
    pub fn deinit(*_) {
        _.allocator.free(_.counters);
        _.allocator.free(_.prices);
    }

    /// Resets all probability trees to `PROB_INIT` and forces immediate price refresh.
    pub fn reset(*_) {
        initProbs(&_.choice);
        let p: usize = 0;
        while (p < POS_STATES_MAX) {
            initProbs(&_.low[p]);
            initProbs(&_.mid[p]);
            p += 1;
        }
        initProbs(&_.high);
        @memset(_.counters, 0);
    }

    /// Encodes a match or rep length `len` (`>= MATCH_LEN_MIN`) at `pos_state`.
    pub fn encode(*_, len: u32, pos_state: u32, rc: *RangeEncoder): !void {
        const ps: usize = @intCast(pos_state);
        let sym: usize = @as(usize, @intCast(len)) - MATCH_LEN_MIN;
        if (sym < LOW_SYMBOLS) {
            try rc.encodeBit(&_.choice[0], 0);
            try rc.encodeBitTree(&_.low[ps], @intCast(sym));
        } else {
            try rc.encodeBit(&_.choice[0], 1);
            sym -= LOW_SYMBOLS;
            if (sym < MID_SYMBOLS) {
                try rc.encodeBit(&_.choice[1], 0);
                try rc.encodeBitTree(&_.mid[ps], @intCast(sym));
            } else {
                try rc.encodeBit(&_.choice[1], 1);
                try rc.encodeBitTree(&_.high, @intCast(sym - MID_SYMBOLS));
            }
        }
        _.counters[ps] -%= 1;
    }

    /// Returns the cached bit price of encoding `len` at `pos_state`.
    pub fn getPrice(len: usize, pos_state: usize): u32 {
        const sym: usize = len - MATCH_LEN_MIN;
        return _.prices[pos_state * _.len_symbols + sym];
    }

    /// Refreshes cached length prices for any `pos_state` whose counter has expired.
    pub fn updatePrices(*_) {
        let ps: usize = 0;
        while (ps < _.pos_states) {
            if (_.counters[ps] <= 0) {
                _.counters[ps] = PRICE_UPDATE_INTERVAL;
                _.updatePricesForState(ps);
            }
            ps += 1;
        }
    }

    /// Recomputes all length symbol prices for a single `pos_state`.
    fn updatePricesForState(*_, pos_state: usize) {
        const base: usize = pos_state * _.len_symbols;
        let choice0_price: u32 = getBitPrice(_.choice[0], 0);
        let i: usize = 0;
        while (i < LOW_SYMBOLS) {
            _.prices[base + i] = choice0_price + getBitTreePrice(&_.low[pos_state], @intCast(i));
            i += 1;
        }

        choice0_price = getBitPrice(_.choice[0], 1);
        let choice1_price: u32 = getBitPrice(_.choice[1], 0);
        i = LOW_SYMBOLS;
        while (i < LOW_SYMBOLS + MID_SYMBOLS) {
            _.prices[base + i] = choice0_price +
                choice1_price +
                getBitTreePrice(&_.mid[pos_state], @intCast(i - LOW_SYMBOLS));
            i += 1;
        }

        const high_start: usize = LOW_SYMBOLS + MID_SYMBOLS;
        choice1_price = getBitPrice(_.choice[1], 1);
        i = high_start;
        while (i < _.len_symbols) {
            _.prices[base + i] = choice0_price +
                choice1_price +
                getBitTreePrice(&_.high, @intCast(i - high_start));
            i += 1;
        }
    }
}

// ============================================================================
// LiteralEncoder
// ============================================================================

/// Adaptive literal encoder supporting both normal and match-byte-conditioned
/// literal coding (`lzma_rust2::enc::encoder::LiteralEncoder`).
pub struct LiteralEncoder {
    pub allocator: std.mem.Allocator,
    pub lc: u32,
    pub lp: u32,
    pub literal_pos_mask: u32,
    pub sub_probs: [][0x300]u16,

    /// Returns the estimated memory usage in KiB for `1 << (lc + lp)` literal sub-coders.
    pub static fn getMemUsage(lc: u32, lp: u32): u32 {
        const shift: u32 = lc + lp;
        if (shift > 16) return 0xFFFFFFFF;
        const sh: u5 = @intCast(shift);
        const count: u32 = @as(u32, 1) << sh;
        const bytes: u64 = @as(u64, count) * @as(u64, 0x300 * 2);
        return @intCast((bytes + 1023) / 1024);
    }

    /// Allocates and initializes `1 << (lc + lp)` literal sub-coder tables.
    pub static fn init(allocator: std.mem.Allocator, lc: u32, lp: u32): !LiteralEncoder {
        const lp_shift: u5 = @intCast(lp);
        const total_shift: u6 = @intCast(lc + lp);
        const sub_count: usize = @as(usize, 1) << total_shift;
        const tables = try allocator.alloc([0x300]u16, sub_count);

        let le = LiteralEncoder {
            allocator: allocator,
            lc: lc,
            lp: lp,
            literal_pos_mask: (@as(u32, 1) << lp_shift) - 1,
            sub_probs: tables,
        };
        le.reset();
        return le;
    }

    /// Frees the literal sub-coder probability tables.
    pub fn deinit(*_) {
        _.allocator.free(_.sub_probs);
    }

    /// Resets every literal sub-coder probability entry to `PROB_INIT`.
    pub fn reset(*_) {
        let i: usize = 0;
        while (i < _.sub_probs.len) {
            initProbs(&_.sub_probs[i]);
            i += 1;
        }
    }

    /// Maps `(prev_byte, pos)` to a literal sub-coder index in `0..(1 << (lc + lp))`.
    pub fn getSubCoderIndex(prev_byte: u32, pos: u32): usize {
        const rshift: u5 = @intCast(8 - _.lc);
        const lshift: u5 = @intCast(_.lc);
        const low_part: u32 = prev_byte >> rshift;
        const high_part: u32 = (pos & _.literal_pos_mask) << lshift;
        return @intCast(low_part + high_part);
    }

    /// Encodes the very first literal byte of a stream using sub-coder 0.
    pub fn encodeInit(
        *_,
        lz: *const LzEncoder,
        read_ahead: i32,
        coder: *LzmaCoder,
        rc: *RangeEncoder,
    ): !void {
        try _.encodeSub(0, lz, read_ahead, coder, rc);
    }

    /// Encodes the literal byte at `read_ahead` using the context sub-coder selected by
    /// the preceding byte and stream position.
    pub fn encode(
        *_,
        lz: *const LzEncoder,
        read_ahead: i32,
        coder: *LzmaCoder,
        rc: *RangeEncoder,
    ): !void {
        const prev_byte: u32 = @as(u32, lz.data.getByteBackward(1 + read_ahead));
        const pos_u32: u32 = @bitCast(lz.data.getPos() - read_ahead);
        const sub_idx: usize = _.getSubCoderIndex(prev_byte, pos_u32);
        try _.encodeSub(sub_idx, lz, read_ahead, coder, rc);
    }

    /// Encodes a literal byte using sub-coder `sub_idx` (normal or matched-literal mode).
    fn encodeSub(
        *_,
        sub_idx: usize,
        lz: *const LzEncoder,
        read_ahead: i32,
        coder: *LzmaCoder,
        rc: *RangeEncoder,
    ): !void {
        let symbol: u32 = @as(u32, lz.data.getByteBackward(read_ahead)) | 0x100;
        const probs = &_.sub_probs[sub_idx];

        if (coder.state.isLiteral()) {
            while (true) {
                const prob_idx: usize = @intCast(symbol >> 8);
                const bit: u32 = (symbol >> 7) & 1;
                try rc.encodeBit(&probs[prob_idx], bit);
                symbol <<= 1;
                if (symbol >= 0x10000) break;
            }
        } else {
            let match_byte: u32 = @as(u32, lz.data.getByteBackward(coder.reps[0] + 1 + read_ahead));
            let offset: u32 = 0x100;
            while (true) {
                match_byte <<= 1;
                const match_bit: u32 = match_byte & offset;
                const prob_idx: usize = @intCast(offset + match_bit + (symbol >> 8));
                const bit: u32 = (symbol >> 7) & 1;
                try rc.encodeBit(&probs[prob_idx], bit);
                symbol <<= 1;
                offset &= ~(match_byte ^ symbol);
                if (symbol >= 0x10000) break;
            }
        }

        coder.state.updateLiteral();
    }

    /// Returns the estimated bit price of encoding `cur_byte` as a literal in `state`.
    pub fn getPrice(
        coder: *const LzmaCoder,
        cur_byte: u32,
        match_byte: u32,
        prev_byte: u32,
        pos: u32,
        state: State,
    ): u32 {
        const ps: usize = @intCast(pos & coder.pos_mask);
        let price: u32 = getBitPrice(coder.is_match[state.get()][ps], 0);
        const sub_idx: usize = _.getSubCoderIndex(prev_byte, pos);
        if (state.isLiteral()) {
            price += _.getNormalPrice(sub_idx, cur_byte);
        } else {
            price += _.getMatchedPrice(sub_idx, cur_byte, match_byte);
        }
        return price;
    }

    /// Estimates the bit price of encoding `symbol` in normal literal mode.
    fn getNormalPrice(sub_idx: usize, byte_val: u32): u32 {
        let price: u32 = 0;
        let symbol: u32 = byte_val | 0x100;
        const probs = &_.sub_probs[sub_idx];
        while (true) {
            const prob_idx: usize = @intCast(symbol >> 8);
            const bit: u32 = (symbol >> 7) & 1;
            price += getBitPrice(probs[prob_idx], bit);
            symbol <<= 1;
            if (symbol >= 0x10000) break;
        }
        return price;
    }

    /// Estimates the bit price of encoding `symbol` in matched-literal mode.
    fn getMatchedPrice(sub_idx: usize, byte_val: u32, initial_match_byte: u32): u32 {
        let price: u32 = 0;
        let offset: u32 = 0x100;
        let match_byte: u32 = initial_match_byte;
        let symbol: u32 = byte_val | 0x100;
        const probs = &_.sub_probs[sub_idx];
        while (true) {
            match_byte <<= 1;
            const match_bit: u32 = match_byte & offset;
            const prob_idx: usize = @intCast(offset + match_bit + (symbol >> 8));
            const bit: u32 = (symbol >> 7) & 1;
            price += getBitPrice(probs[prob_idx], bit);
            symbol <<= 1;
            offset &= ~(match_byte ^ symbol);
            if (symbol >= 0x10000) break;
        }
        return price;
    }
}

// ============================================================================
// Optimum (DP Optimal Parsing Table Entry)
// ============================================================================

/// Dynamic-programming state node used by `Normal` mode optimal parsing
/// (`lzma_rust2::enc::encoder_normal::Optimum`).
pub struct Optimum {
    pub state: State,
    pub reps: [REPS]i32,
    pub price: u32,
    pub opt_prev: usize,
    pub back_prev: i32,
    pub prev1_is_literal: bool,
    pub has_prev2: bool,
    pub opt_prev2: usize,
    pub back_prev2: i32,

    /// Returns a zero-initialized `Optimum` node.
    pub static fn init(): Optimum {
        return Optimum {
            state: State.init(),
            reps: [0; REPS],
            price: OPTIMUM_INFINITY_PRICE,
            opt_prev: 0,
            back_prev: 0,
            prev1_is_literal: false,
            has_prev2: false,
            opt_prev2: 0,
            back_prev2: 0,
        };
    }

    /// Resets the node price to infinity.
    pub fn reset(*_) {
        _.price = OPTIMUM_INFINITY_PRICE;
    }

    /// Records a single-step transition (literal, shortrep, rep, or normal match).
    pub fn set1(*_, new_price: u32, opt_cur: usize, back: i32) {
        _.price = new_price;
        _.opt_prev = opt_cur;
        _.back_prev = back;
        _.prev1_is_literal = false;
    }

    /// Records a two-step transition: literal at `opt_cur` followed by `back` (rep0).
    pub fn set2(*_, new_price: u32, opt_cur: usize, back: i32) {
        _.price = new_price;
        _.opt_prev = opt_cur + 1;
        _.back_prev = back;
        _.prev1_is_literal = true;
        _.has_prev2 = false;
    }

    /// Records a three-step transition: match/rep `back2` of `len2`, literal, then `back` (rep0).
    pub fn set3(*_, new_price: u32, opt_cur: usize, back2: i32, len2: usize, back: i32) {
        _.price = new_price;
        _.opt_prev = opt_cur + len2 + 1;
        _.back_prev = back;
        _.prev1_is_literal = true;
        _.has_prev2 = true;
        _.opt_prev2 = opt_cur;
        _.back_prev2 = back2;
    }
}

// ============================================================================
// LzmaEncData (Cached Price Tables & Symbol Cursor)
// ============================================================================

/// Auxiliary mutable encoding state and cached distance/alignment price tables.
pub struct LzmaEncData {
    pub allocator: std.mem.Allocator,
    pub nice_len: usize,
    pub dist_price_count: i32,
    pub align_price_count: i32,
    pub dist_slot_prices_size: u32,
    pub dist_slot_prices: []u32,
    pub full_dist_prices: [DIST_STATES][FULL_DISTANCES]u32,
    pub align_prices: [ALIGN_SIZE]u32,
    pub back: i32,
    pub read_ahead: i32,
    pub uncompressed_size: u32,

    /// Allocates distance slot price tables for `dict_size` and `nice_len`.
    pub static fn init(
        allocator: std.mem.Allocator,
        dict_size: u32,
        nice_len: usize,
    ): !LzmaEncData {
        const slot_count: u32 = LzmaEncoder.getDistSlot(dict_size - 1) + 1;
        const total_slots: usize = DIST_STATES * @as(usize, @intCast(slot_count));
        const slot_prices = try allocator.alloc(u32, total_slots);
        @memset(slot_prices, 0);

        return LzmaEncData {
            allocator: allocator,
            nice_len: nice_len,
            dist_price_count: 0,
            align_price_count: 0,
            dist_slot_prices_size: slot_count,
            dist_slot_prices: slot_prices,
            full_dist_prices: [[0; FULL_DISTANCES]; DIST_STATES],
            align_prices: [0; ALIGN_SIZE],
            back: 0,
            read_ahead: -1,
            uncompressed_size: 0,
        };
    }

    /// Releases the distance slot price table.
    pub fn deinit(*_) {
        _.allocator.free(_.dist_slot_prices);
    }

    /// Reads the cached distance slot price for `(dist_state, dist_slot)`.
    pub fn getDistSlotPrice(dist_state: usize, dist_slot: usize): u32 {
        const stride: usize = @intCast(_.dist_slot_prices_size);
        return _.dist_slot_prices[dist_state * stride + dist_slot];
    }

    /// Writes the cached distance slot price for `(dist_state, dist_slot)`.
    pub fn setDistSlotPrice(*_, dist_state: usize, dist_slot: usize, price: u32) {
        const stride: usize = @intCast(_.dist_slot_prices_size);
        _.dist_slot_prices[dist_state * stride + dist_slot] = price;
    }
}

// ============================================================================
// Fast Mode Helper
// ============================================================================

/// Returns `true` when `small_dist` is at least 128x closer than `big_dist`,
/// justifying a 1-byte shorter match in `Fast` mode.
fn changePair(small_dist: u32, big_dist: u32): bool {
    return small_dist < (big_dist >> 7);
}

// ============================================================================
// LzmaEncoder (Core LZMA1 / LZMA2 / MicroLZMA Symbol Encoder)
// ============================================================================

/// Full LZMA symbol encoder supporting both `Fast` (greedy/lazy) and `Normal`
/// (4096-node DP optimal parsing) modes (`lzma_rust2::enc::encoder::LzmaEncoder`).
pub struct LzmaEncoder {
    pub allocator: std.mem.Allocator,
    pub mode: EncodeMode,
    pub coder: LzmaCoder,
    pub lz: LzEncoder,
    pub literal_encoder: LiteralEncoder,
    pub match_len_encoder: LengthEncoder,
    pub rep_len_encoder: LengthEncoder,
    pub data: LzmaEncData,
    pub opts: []Optimum,
    pub opt_cur: usize,
    pub opt_end: usize,

    /// Maps a 0-based LZMA distance to its 6-bit distance slot (`0..63`).
    pub static fn getDistSlot(dist: u32): u32 {
        if (dist <= @as(u32, @intCast(DIST_MODEL_START))) {
            return dist;
        }
        let n: u32 = dist;
        let i: u32 = 31;

        if ((n & 0xFFFF0000) == 0) {
            n <<= 16;
            i = 15;
        }
        if ((n & 0xFF000000) == 0) {
            n <<= 8;
            i -= 8;
        }
        if ((n & 0xF0000000) == 0) {
            n <<= 4;
            i -= 4;
        }
        if ((n & 0xC0000000) == 0) {
            n <<= 2;
            i -= 2;
        }
        if ((n & 0x80000000) == 0) {
            i -= 1;
        }

        const shift: u5 = @intCast(i - 1);
        return (i << 1) + ((dist >> shift) & 1);
    }

    /// Returns the estimated encoder memory usage in KiB.
    pub static fn getMemUsage(
        mode: EncodeMode,
        lc: u32,
        lp: u32,
        dict_size: u32,
        extra_size_before: u32,
        mf: MatchFinderMode,
    ): u32 {
        const base: u32 = @as(u32, 68) +| LiteralEncoder.getMemUsage(lc, lp);
        const mode_before: u32 = mode.extraSizeBefore();
        const eff_before: u32 = if (extra_size_before > mode_before) extra_size_before else mode_before;
        let mode_mem: u32 = LzEncoder.getMemoryUsage(
            dict_size,
            eff_before,
            mode.extraSizeAfter(),
            @intCast(MATCH_LEN_MAX),
            mf,
        );
        if (mode == EncodeMode.Normal) {
            mode_mem +|= (@as(u32, @intCast(OPTS_COUNT)) * 64) / 1024;
        }
        return base +| mode_mem;
    }

    /// Allocates and initializes a new `LzmaEncoder`.
    pub static fn init(
        allocator: std.mem.Allocator,
        mode: EncodeMode,
        lc: u32,
        lp: u32,
        pb: u32,
        mf: MatchFinderMode,
        depth_limit: i32,
        dict_size: u32,
        nice_len: usize,
    ): !LzmaEncoder {
        const extra_before: u32 = mode.extraSizeBefore();
        const extra_after: u32 = mode.extraSizeAfter();

        let lz = try LzEncoder.init(
            allocator,
            mf,
            dict_size,
            extra_before,
            extra_after,
            @intCast(nice_len),
            @intCast(MATCH_LEN_MAX),
            depth_limit,
        );
        errdefer lz.deinit();

        let literal_enc = try LiteralEncoder.init(allocator, lc, lp);
        errdefer literal_enc.deinit();

        let match_len_enc = try LengthEncoder.init(allocator, pb, nice_len);
        errdefer match_len_enc.deinit();

        let rep_len_enc = try LengthEncoder.init(allocator, pb, nice_len);
        errdefer rep_len_enc.deinit();

        let enc_data = try LzmaEncData.init(allocator, dict_size, nice_len);
        errdefer enc_data.deinit();

        const opt_len: usize = if (mode == EncodeMode.Normal) OPTS_COUNT else 0;
        let opts_buf = try allocator.alloc(Optimum, opt_len);
        errdefer allocator.free(opts_buf);
        let oi: usize = 0;
        while (oi < opts_buf.len) {
            opts_buf[oi] = Optimum.init();
            oi += 1;
        }

        let enc = LzmaEncoder {
            allocator: allocator,
            mode: mode,
            coder: LzmaCoder.init(pb),
            lz: lz,
            literal_encoder: literal_enc,
            match_len_encoder: match_len_enc,
            rep_len_encoder: rep_len_enc,
            data: enc_data,
            opts: opts_buf,
            opt_cur: 0,
            opt_end: 0,
        };
        enc.reset();
        return enc;
    }

    /// Releases all buffers owned by this `LzmaEncoder`.
    pub fn deinit(*_) {
        _.allocator.free(_.opts);
        _.data.deinit();
        _.rep_len_encoder.deinit();
        _.match_len_encoder.deinit();
        _.literal_encoder.deinit();
        _.lz.deinit();
    }

    /// Resets probability models and DP parsing cursors (preserving dictionary history).
    pub fn reset(*_) {
        _.coder.reset();
        _.literal_encoder.reset();
        _.match_len_encoder.reset();
        _.rep_len_encoder.reset();
        _.data.dist_price_count = 0;
        _.data.align_price_count = 0;
        _.data.uncompressed_size += @as(u32, @intCast(_.data.read_ahead + 1));
        _.data.read_ahead = -1;
        _.opt_cur = 0;
        _.opt_end = 0;
    }

    /// Fully resets both the sliding window and all probability/DP state for a fresh stream.
    pub fn resetStream(*_) {
        _.lz.reset();
        _.data.read_ahead = -1;
        _.reset();
        _.data.uncompressed_size = 0;
        _.data.back = 0;
    }

    /// Resets the per-chunk uncompressed byte counter to zero.
    pub fn resetUncompressedSize(*_) {
        _.data.uncompressed_size = 0;
    }

    /// Encodes all available symbols in the sliding window into `rc` for LZMA1 streams.
    pub fn encodeForLzma1(*_, rc: *RangeEncoder): !void {
        if (!_.lz.isStarted()) {
            if (!(try _.encodeInit(rc))) {
                return;
            }
        }
        while (try _.encodeSymbol(rc)) {}
    }

    /// Emits the standard LZMA1 end-of-payload marker (`dist = u32::MAX`, `len = 2`).
    pub fn encodeLzma1EndMarker(*_, rc: *RangeEncoder): !void {
        const pos_u32: u32 = @bitCast(_.lz.getPos() - _.data.read_ahead);
        const pos_state: u32 = pos_u32 & _.coder.pos_mask;
        const st: usize = _.coder.state.get();
        const ps: usize = @intCast(pos_state);
        try rc.encodeBit(&_.coder.is_match[st][ps], 1);
        try rc.encodeBit(&_.coder.is_rep[st], 0);
        try _.encodeMatch(0xFFFFFFFF, @intCast(MATCH_LEN_MIN), pos_state, rc);
    }

    /// Encodes symbols for an LZMA2 chunk until either the chunk limits are reached
    /// (returns `true`) or more input is needed (returns `false`).
    pub fn encodeForLzma2(*_, rc: *RangeEncoder): !bool {
        if (!_.lz.isStarted()) {
            if (!(try _.encodeInit(rc))) {
                return false;
            }
        }
        while (_.data.uncompressed_size <= LZMA2_UNCOMPRESSED_LIMIT and
            rc.pendingSize() <= LZMA2_COMPRESSED_LIMIT)
        {
            if (!(try _.encodeSymbol(rc))) {
                return false;
            }
        }
        return true;
    }

    /// Encodes symbols into `rc` without exceeding `limit` pending bytes (used by MicroLZMA).
    /// Returns `true` if encoding stopped due to the byte limit (after rolling back the last symbol),
    /// or `false` if all currently buffered data was encoded.
    pub fn encodeForLimit(*_, rc: *RangeEncoder, limit: usize): !bool {
        if (!_.lz.isStarted()) {
            const cp = RangeEncoderCheckpoint.capture(rc);
            if (!(try _.encodeInit(rc))) {
                return false;
            }
            if (rc.pendingSize() > limit) {
                cp.restore(rc);
                _.data.uncompressed_size = 0;
                return true;
            }
        }
        while (true) {
            const cp = RangeEncoderCheckpoint.capture(rc);
            const consumed: u32 = _.data.uncompressed_size;
            if (!(try _.encodeSymbol(rc))) {
                return false;
            }
            if (rc.pendingSize() > limit) {
                cp.restore(rc);
                _.data.uncompressed_size = consumed;
                return true;
            }
        }
    }

    /// Encodes the mandatory first byte of an LZMA stream as a literal.
    fn encodeInit(*_, rc: *RangeEncoder): !bool {
        if (!_.lz.hasEnoughData(0)) {
            return false;
        }
        _.skip(1);
        const st: usize = _.coder.state.get();
        try rc.encodeBit(&_.coder.is_match[st][0], 0);
        try _.literal_encoder.encodeInit(&_.lz, _.data.read_ahead, &_.coder, rc);
        _.data.read_ahead -= 1;
        _.data.uncompressed_size += 1;
        return true;
    }

    /// Selects and encodes the next LZMA symbol (literal, shortrep, longrep, or normal match).
    fn encodeSymbol(*_, rc: *RangeEncoder): !bool {
        if (!_.lz.hasEnoughData(_.data.read_ahead + 1)) {
            return false;
        }
        const len: u32 = _.getNextSymbol();
        const pos_u32: u32 = @bitCast(_.lz.getPos() - _.data.read_ahead);
        const pos_state: u32 = pos_u32 & _.coder.pos_mask;
        const st: usize = _.coder.state.get();
        const ps: usize = @intCast(pos_state);

        if (_.data.back == -1) {
            try rc.encodeBit(&_.coder.is_match[st][ps], 0);
            try _.literal_encoder.encode(&_.lz, _.data.read_ahead, &_.coder, rc);
        } else {
            try rc.encodeBit(&_.coder.is_match[st][ps], 1);
            if (_.data.back < @as(i32, @intCast(REPS))) {
                try rc.encodeBit(&_.coder.is_rep[st], 1);
                try _.encodeRepMatch(@intCast(_.data.back), len, pos_state, rc);
            } else {
                try rc.encodeBit(&_.coder.is_rep[st], 0);
                const dist: u32 = @intCast(_.data.back - @as(i32, @intCast(REPS)));
                try _.encodeMatch(dist, len, pos_state, rc);
            }
        }
        _.data.read_ahead -= @as(i32, @intCast(len));
        _.data.uncompressed_size += len;
        return true;
    }

    /// Encodes a normal match with 0-based distance `dist` and length `len`.
    fn encodeMatch(*_, dist: u32, len: u32, pos_state: u32, rc: *RangeEncoder): !void {
        _.coder.state.updateMatch();
        try _.match_len_encoder.encode(len, pos_state, rc);

        const dist_slot: u32 = LzmaEncoder.getDistSlot(dist);
        const dstate: usize = getDistState(@intCast(len));
        try rc.encodeBitTree(&_.coder.dist_slots[dstate], dist_slot);

        if (@as(usize, @intCast(dist_slot)) >= DIST_MODEL_START) {
            const footer_bits: u32 = (dist_slot >> 1) -% 1;
            const fb_shift: u5 = @intCast(footer_bits);
            const base: u32 = (2 | (dist_slot & 1)) << fb_shift;
            const dist_reduced: u32 = dist - base;

            if (@as(usize, @intCast(dist_slot)) < DIST_MODEL_END) {
                const special_idx: usize = @as(usize, @intCast(dist_slot)) - DIST_MODEL_START;
                try rc.encodeReverseBitTree(_.coder.getDistSpecial(special_idx), dist_reduced);
            } else {
                const align_bits_u32: u32 = @intCast(ALIGN_BITS);
                const align_shift: u5 = @intCast(ALIGN_BITS);
                try rc.encodeDirectBits(dist_reduced >> align_shift, footer_bits - align_bits_u32);
                try rc.encodeReverseBitTree(
                    &_.coder.dist_align,
                    dist_reduced & @as(u32, @intCast(ALIGN_MASK)),
                );
                _.data.align_price_count -= 1;
            }
        }

        _.coder.reps[3] = _.coder.reps[2];
        _.coder.reps[2] = _.coder.reps[1];
        _.coder.reps[1] = _.coder.reps[0];
        _.coder.reps[0] = @bitCast(dist);

        _.data.dist_price_count -= 1;
    }

    /// Encodes a repeated match (shortrep when `rep == 0 && len == 1`, otherwise longrep0..3).
    fn encodeRepMatch(*_, rep: u32, len: u32, pos_state: u32, rc: *RangeEncoder): !void {
        const st: usize = _.coder.state.get();
        const ps: usize = @intCast(pos_state);

        if (rep == 0) {
            try rc.encodeBit(&_.coder.is_rep0[st], 0);
            const is_long: u32 = if (len == 1) 0 else 1;
            try rc.encodeBit(&_.coder.is_rep0_long[st][ps], is_long);
        } else {
            const rep_idx: usize = @intCast(rep);
            const dist: i32 = _.coder.reps[rep_idx];
            try rc.encodeBit(&_.coder.is_rep0[st], 1);

            if (rep == 1) {
                try rc.encodeBit(&_.coder.is_rep1[st], 0);
            } else {
                try rc.encodeBit(&_.coder.is_rep1[st], 1);
                try rc.encodeBit(&_.coder.is_rep2[st], rep - 2);
                if (rep == 3) {
                    _.coder.reps[3] = _.coder.reps[2];
                }
                _.coder.reps[2] = _.coder.reps[1];
            }

            _.coder.reps[1] = _.coder.reps[0];
            _.coder.reps[0] = dist;
        }

        if (len == 1) {
            _.coder.state.updateShortRep();
        } else {
            try _.rep_len_encoder.encode(len, pos_state, rc);
            _.coder.state.updateLongRep();
        }
    }

    /// Advances `read_ahead` by 1 and runs the match finder at the new position.
    pub fn findMatches(*_) {
        _.data.read_ahead += 1;
        _.lz.findMatches();
    }

    /// Advances `read_ahead` and the match finder by `len` bytes.
    pub fn skip(*_, len: usize) {
        _.data.read_ahead += @as(i32, @intCast(len));
        _.lz.skip(len);
    }

    // ------------------------------------------------------------------------
    // Price Estimation & Table Updates
    // ------------------------------------------------------------------------

    pub fn getAnyMatchPrice(state: State, pos_state: u32): u32 {
        const ps: usize = @intCast(pos_state);
        return getBitPrice(_.coder.is_match[state.get()][ps], 1);
    }

    pub fn getNormalMatchPrice(any_match_price: u32, state: State): u32 {
        return any_match_price + getBitPrice(_.coder.is_rep[state.get()], 0);
    }

    pub fn getAnyRepPrice(any_match_price: u32, state: State): u32 {
        return any_match_price + getBitPrice(_.coder.is_rep[state.get()], 1);
    }

    pub fn getShortRepPrice(any_rep_price: u32, state: State, pos_state: u32): u32 {
        const st: usize = state.get();
        const ps: usize = @intCast(pos_state);
        return any_rep_price +
            getBitPrice(_.coder.is_rep0[st], 0) +
            getBitPrice(_.coder.is_rep0_long[st][ps], 0);
    }

    pub fn getLongRepPrice(any_rep_price: u32, rep: u32, state: State, pos_state: u32): u32 {
        const st: usize = state.get();
        const ps: usize = @intCast(pos_state);
        let price: u32 = any_rep_price;
        if (rep == 0) {
            price += getBitPrice(_.coder.is_rep0[st], 0) +
                getBitPrice(_.coder.is_rep0_long[st][ps], 1);
        } else {
            price += getBitPrice(_.coder.is_rep0[st], 1);
            if (rep == 1) {
                price += getBitPrice(_.coder.is_rep1[st], 0);
            } else {
                price += getBitPrice(_.coder.is_rep1[st], 1) +
                    getBitPrice(_.coder.is_rep2[st], rep - 2);
            }
        }
        return price;
    }

    pub fn getLongRepAndLenPrice(rep: u32, len: u32, state: State, pos_state: u32): u32 {
        const any_match: u32 = _.getAnyMatchPrice(state, pos_state);
        const any_rep: u32 = _.getAnyRepPrice(any_match, state);
        const long_rep: u32 = _.getLongRepPrice(any_rep, rep, state, pos_state);
        return long_rep + _.rep_len_encoder.getPrice(@intCast(len), @intCast(pos_state));
    }

    pub fn getMatchAndLenPrice(
        normal_match_price: u32,
        dist: u32,
        len: u32,
        pos_state: u32,
    ): u32 {
        let price: u32 = normal_match_price +
            _.match_len_encoder.getPrice(@intCast(len), @intCast(pos_state));
        const dstate: usize = getDistState(@intCast(len));

        if (dist < @as(u32, @intCast(FULL_DISTANCES))) {
            const d_idx: usize = @intCast(dist);
            price += _.data.full_dist_prices[dstate][d_idx];
        } else {
            const dist_slot: usize = @intCast(LzmaEncoder.getDistSlot(dist));
            const align_idx: usize = @intCast(dist & @as(u32, @intCast(ALIGN_MASK)));
            price += _.data.getDistSlotPrice(dstate, dist_slot) + _.data.align_prices[align_idx];
        }
        return price;
    }

    /// Recomputes cached distance slot and full-distance price tables.
    pub fn updateDistPrices(*_) {
        _.data.dist_price_count = DIST_PRICE_UPDATE_INTERVAL;
        const slot_limit: usize = @intCast(_.data.dist_slot_prices_size);

        let dstate: usize = 0;
        while (dstate < DIST_STATES) {
            let slot: usize = 0;
            while (slot < slot_limit) {
                const p: u32 = getBitTreePrice(&_.coder.dist_slots[dstate], @intCast(slot));
                _.data.setDistSlotPrice(dstate, slot, p);
                slot += 1;
            }

            slot = DIST_MODEL_END;
            while (slot < slot_limit) {
                const direct_count: u32 = @as(u32, @intCast(slot >> 1)) - 1 - @as(u32, @intCast(ALIGN_BITS));
                const cur_p: u32 = _.data.getDistSlotPrice(dstate, slot);
                _.data.setDistSlotPrice(dstate, slot, cur_p + getDirectBitsPrice(direct_count));
                slot += 1;
            }

            let dist: usize = 0;
            while (dist < DIST_MODEL_START) {
                _.data.full_dist_prices[dstate][dist] = _.data.getDistSlotPrice(dstate, dist);
                dist += 1;
            }
            dstate += 1;
        }

        let dist: usize = DIST_MODEL_START;
        let dist_slot: usize = DIST_MODEL_START;
        while (dist_slot < DIST_MODEL_END) {
            const footer_bits: u6 = @intCast((dist_slot >> 1) - 1);
            const base: usize = (2 | (dist_slot & 1)) << footer_bits;
            const special_idx: usize = dist_slot - DIST_MODEL_START;
            const special_probs = _.coder.getDistSpecialConst(special_idx);
            const limit: usize = special_probs.len;

            let k: usize = 0;
            while (k < limit) {
                const dist_reduced: u32 = @intCast(dist - base);
                const price: u32 = getReverseBitTreePrice(special_probs, dist_reduced);
                let ds: usize = 0;
                while (ds < DIST_STATES) {
                    _.data.full_dist_prices[ds][dist] = _.data.getDistSlotPrice(ds, dist_slot) + price;
                    ds += 1;
                }
                dist += 1;
                k += 1;
            }
            dist_slot += 1;
        }
    }

    /// Recomputes the 16-entry alignment bit-price table.
    fn updateAlignPrices(*_) {
        _.data.align_price_count = ALIGN_PRICE_UPDATE_INTERVAL;
        let i: usize = 0;
        while (i < ALIGN_SIZE) {
            _.data.align_prices[i] = getReverseBitTreePrice(&_.coder.dist_align, @intCast(i));
            i += 1;
        }
    }

    /// Updates any expired distance, alignment, and length price tables.
    pub fn updatePrices(*_) {
        if (_.data.dist_price_count <= 0) {
            _.updateDistPrices();
        }
        if (_.data.align_price_count <= 0) {
            _.updateAlignPrices();
        }
        _.match_len_encoder.updatePrices();
        _.rep_len_encoder.updatePrices();
    }

    // ------------------------------------------------------------------------
    // Symbol Selection Dispatch (Fast vs Normal)
    // ------------------------------------------------------------------------

    fn getNextSymbol(*_): u32 {
        return switch (_.mode) {
            EncodeMode.Fast => _.getNextSymbolFast(),
            EncodeMode.Normal => _.getNextSymbolNormal(),
        };
    }

    // ------------------------------------------------------------------------
    // Fast Mode Symbol Selection (src/enc/encoder_fast.rs)
    // ------------------------------------------------------------------------

    fn getNextSymbolFast(*_): u32 {
        if (_.data.read_ahead == -1) {
            _.findMatches();
        }

        _.data.back = -1;
        const raw_avail: i32 = _.lz.data.getAvail();
        const max_l: i32 = @intCast(MATCH_LEN_MAX);
        const avail: i32 = if (raw_avail < max_l) raw_avail else max_l;
        if (avail < @as(i32, @intCast(MATCH_LEN_MIN))) {
            return 1;
        }

        let best_rep_len: usize = 0;
        let best_rep_index: usize = 0;
        let rep: usize = 0;
        while (rep < REPS) {
            const rlen: usize = _.lz.data.getMatchLen(_.coder.reps[rep], avail);
            if (rlen >= MATCH_LEN_MIN) {
                if (rlen >= _.data.nice_len) {
                    _.data.back = @intCast(rep);
                    _.skip(rlen - 1);
                    return @intCast(rlen);
                }
                if (rlen > best_rep_len) {
                    best_rep_index = rep;
                    best_rep_len = rlen;
                }
            }
            rep += 1;
        }

        let main_len: u32 = 0;
        let main_dist: i32 = 0;
        let matches = _.lz.matchesMut();
        if (matches.count > 0) {
            let last_i: usize = @intCast(matches.count - 1);
            main_len = matches.len[last_i];
            main_dist = matches.dist[last_i];

            if (@as(usize, @intCast(main_len)) >= _.data.nice_len) {
                _.data.back = main_dist + @as(i32, @intCast(REPS));
                _.skip(@as(usize, @intCast(main_len - 1)));
                return main_len;
            }

            while (matches.count > 1) {
                const prev_i: usize = @intCast(matches.count - 2);
                if (main_len != matches.len[prev_i] + 1) {
                    break;
                }
                if (!changePair(@bitCast(matches.dist[prev_i]), @bitCast(main_dist))) {
                    break;
                }
                matches.count -= 1;
                last_i = @intCast(matches.count - 1);
                main_len = matches.len[last_i];
                main_dist = matches.dist[last_i];
            }

            if (main_len == @as(u32, @intCast(MATCH_LEN_MIN)) and main_dist >= 0x80) {
                main_len = 1;
            }
        }

        if (best_rep_len >= MATCH_LEN_MIN and
            (best_rep_len + 1 >= @as(usize, @intCast(main_len)) or
                (best_rep_len + 2 >= @as(usize, @intCast(main_len)) and main_dist >= (1 << 9)) or
                (best_rep_len + 3 >= @as(usize, @intCast(main_len)) and main_dist >= (1 << 15))))
        {
            _.data.back = @intCast(best_rep_index);
            _.skip(best_rep_len - 1);
            return @intCast(best_rep_len);
        }

        if (main_len < @as(u32, @intCast(MATCH_LEN_MIN)) or avail <= @as(i32, @intCast(MATCH_LEN_MIN))) {
            return 1;
        }

        // Lazy evaluation: inspect next position's match to see if emitting a literal is better.
        _.findMatches();
        const next_matches = _.lz.matchesMut();
        if (next_matches.count > 0) {
            const n_idx: usize = @intCast(next_matches.count - 1);
            const new_len: u32 = next_matches.len[n_idx];
            const new_dist: i32 = next_matches.dist[n_idx];

            if ((new_len >= main_len and new_dist < main_dist) or
                (new_len == main_len + 1 and !changePair(@bitCast(main_dist), @bitCast(new_dist))) or
                new_len > main_len + 1 or
                (new_len + 1 >= main_len and
                    main_len > @as(u32, @intCast(MATCH_LEN_MIN)) and
                    changePair(@bitCast(new_dist), @bitCast(main_dist))))
            {
                return 1;
            }
        }

        const min_l_u32: u32 = @intCast(MATCH_LEN_MIN);
        const limit_u32: u32 = if (main_len - 1 > min_l_u32) main_len - 1 else min_l_u32;
        const limit_i32: i32 = @intCast(limit_u32);
        const limit_usize: usize = @intCast(limit_u32);
        rep = 0;
        while (rep < REPS) {
            if (_.lz.getMatchLen(_.coder.reps[rep], limit_i32) == limit_usize) {
                return 1;
            }
            rep += 1;
        }

        _.data.back = main_dist + @as(i32, @intCast(REPS));
        _.skip(@as(usize, @intCast(main_len - 2)));
        return main_len;
    }

    // ------------------------------------------------------------------------
    // Normal Mode DP Optimal Parsing (src/enc/encoder_normal.rs)
    // ------------------------------------------------------------------------

    /// Reverses the DP back-pointer chain in `opts[0..=opt_cur]` into a forward
    /// playback sequence and returns the first symbol's length.
    fn convertOpts(*_): usize {
        _.opt_end = _.opt_cur;
        let opt_prev: usize = _.opts[_.opt_cur].opt_prev;

        while (true) {
            const opt_index: usize = _.opt_cur;

            if (_.opts[opt_index].prev1_is_literal) {
                _.opts[opt_prev].opt_prev = _.opt_cur;
                _.opts[opt_prev].back_prev = -1;
                _.opt_cur = opt_prev;
                opt_prev -= 1;

                if (_.opts[opt_index].has_prev2) {
                    _.opts[opt_prev].opt_prev = opt_prev + 1;
                    _.opts[opt_prev].back_prev = _.opts[opt_index].back_prev2;
                    _.opt_cur = opt_prev;
                    opt_prev = _.opts[opt_index].opt_prev2;
                }
            }

            const temp: usize = _.opts[opt_prev].opt_prev;
            _.opts[opt_prev].opt_prev = _.opt_cur;
            _.opt_cur = opt_prev;
            opt_prev = temp;
            if (_.opt_cur == 0) {
                break;
            }
        }

        _.opt_cur = _.opts[0].opt_prev;
        _.data.back = _.opts[_.opt_cur].back_prev;
        return _.opt_cur;
    }

    /// Reconstructs the 12-state FSM and 4 repeat distances for `opts[opt_cur]`.
    fn updateOptStateAndReps(*_) {
        const cur: usize = _.opt_cur;
        let opt_prev: usize = _.opts[cur].opt_prev;

        if (_.opts[cur].prev1_is_literal) {
            opt_prev -= 1;
            if (_.opts[cur].has_prev2) {
                const prev2_idx: usize = _.opts[cur].opt_prev2;
                _.opts[cur].state = _.opts[prev2_idx].state;
                if (_.opts[cur].back_prev2 < @as(i32, @intCast(REPS))) {
                    _.opts[cur].state.updateLongRep();
                } else {
                    _.opts[cur].state.updateMatch();
                }
            } else {
                _.opts[cur].state = _.opts[opt_prev].state;
            }
            _.opts[cur].state.updateLiteral();
        } else {
            _.opts[cur].state = _.opts[opt_prev].state;
        }

        if (opt_prev == cur - 1) {
            if (_.opts[cur].back_prev == 0) {
                _.opts[cur].state.updateShortRep();
            } else {
                _.opts[cur].state.updateLiteral();
            }
            _.opts[cur].reps = _.opts[opt_prev].reps;
        } else {
            let back: i32 = 0;
            if (_.opts[cur].prev1_is_literal and _.opts[cur].has_prev2) {
                opt_prev = _.opts[cur].opt_prev2;
                back = _.opts[cur].back_prev2;
                _.opts[cur].state.updateLongRep();
            } else {
                back = _.opts[cur].back_prev;
                if (back < @as(i32, @intCast(REPS))) {
                    _.opts[cur].state.updateLongRep();
                } else {
                    _.opts[cur].state.updateMatch();
                }
            }

            if (back < @as(i32, @intCast(REPS))) {
                const b_idx: usize = @intCast(back);
                _.opts[cur].reps[0] = _.opts[opt_prev].reps[b_idx];
                let r: usize = 1;
                while (r <= b_idx) {
                    _.opts[cur].reps[r] = _.opts[opt_prev].reps[r - 1];
                    r += 1;
                }
                r = b_idx + 1;
                while (r < REPS) {
                    _.opts[cur].reps[r] = _.opts[opt_prev].reps[r];
                    r += 1;
                }
            } else {
                _.opts[cur].reps[0] = back - @as(i32, @intCast(REPS));
                _.opts[cur].reps[1] = _.opts[opt_prev].reps[0];
                _.opts[cur].reps[2] = _.opts[opt_prev].reps[1];
                _.opts[cur].reps[3] = _.opts[opt_prev].reps[2];
            }
        }
    }

    /// Evaluates 1-byte transitions (literal, shortrep, literal + rep0) at `opt_cur`.
    fn calc1BytePrices(*_, pos: u32, pos_state: u32, avail: i32, any_rep_price: u32) {
        const cur: usize = _.opt_cur;
        let next_is_byte: bool = false;
        const cur_byte: u8 = _.lz.getByteBackward(0);
        const match_byte: u8 = _.lz.getByteBackward(_.opts[cur].reps[0] + 1);

        // Try literal.
        const literal_price: u32 = _.opts[cur].price +
            _.literal_encoder.getPrice(
                &_.coder,
                @as(u32, cur_byte),
                @as(u32, match_byte),
                @as(u32, _.lz.getByteBackward(1)),
                pos,
                _.opts[cur].state,
            );
        if (literal_price < _.opts[cur + 1].price) {
            _.opts[cur + 1].set1(literal_price, cur, -1);
            next_is_byte = true;
        }

        // Try short rep.
        if (match_byte == cur_byte and
            (_.opts[cur + 1].opt_prev == cur or _.opts[cur + 1].back_prev != 0))
        {
            const short_rep_price: u32 = _.getShortRepPrice(
                any_rep_price,
                _.opts[cur].state,
                pos_state,
            );
            if (short_rep_price <= _.opts[cur + 1].price) {
                _.opts[cur + 1].set1(short_rep_price, cur, 0);
                next_is_byte = true;
            }
        }

        // Try literal + long rep0 if neither literal nor shortrep won.
        if (!next_is_byte and match_byte != cur_byte and avail > @as(i32, @intCast(MATCH_LEN_MIN))) {
            const nice_i32: i32 = @intCast(_.data.nice_len);
            const len_limit: i32 = if (nice_i32 < avail - 1) nice_i32 else avail - 1;
            const mlen: u32 = _.lz.getMatchLen2(1, _.opts[cur].reps[0], len_limit);

            if (mlen >= @as(u32, @intCast(MATCH_LEN_MIN))) {
                let next_state: State = _.opts[cur].state;
                next_state.updateLiteral();
                const next_pos_state: u32 = (pos + 1) & _.coder.pos_mask;
                const price: u32 = literal_price +
                    _.getLongRepAndLenPrice(0, mlen, next_state, next_pos_state);

                const target: usize = cur + 1 + @as(usize, @intCast(mlen));
                while (_.opt_end < target) {
                    _.opt_end += 1;
                    _.opts[_.opt_end].reset();
                }
                if (price < _.opts[target].price) {
                    _.opts[target].set2(price, cur, 0);
                }
            }
        }
    }

    /// Evaluates repeated match transitions (rep0..3 and rep + literal + rep0) at `opt_cur`.
    /// Returns the starting length for subsequent normal match evaluation.
    fn calcLongRepPrices(*_, pos: u32, pos_state: u32, avail: i32, any_rep_price: u32): usize {
        const cur: usize = _.opt_cur;
        let start_len: usize = MATCH_LEN_MIN;
        const nice_i32: i32 = @intCast(_.data.nice_len);
        const len_limit: i32 = if (avail < nice_i32) avail else nice_i32;

        let rep: usize = 0;
        while (rep < REPS) {
            const mlen: usize = _.lz.getMatchLenFastReject(_.opts[cur].reps[rep], len_limit);
            if (mlen < MATCH_LEN_MIN) {
                rep += 1;
                continue;
            }

            while (_.opt_end < cur + mlen) {
                _.opt_end += 1;
                _.opts[_.opt_end].reset();
            }

            const long_rep_price: u32 = _.getLongRepPrice(
                any_rep_price,
                @intCast(rep),
                _.opts[cur].state,
                pos_state,
            );

            let i: usize = mlen;
            while (i >= MATCH_LEN_MIN) {
                const price: u32 = long_rep_price +
                    _.rep_len_encoder.getPrice(i, @intCast(pos_state));
                if (price < _.opts[cur + i].price) {
                    _.opts[cur + i].set1(price, cur, @intCast(rep));
                }
                i -= 1;
            }

            if (rep == 0) {
                start_len = mlen + 1;
            }

            const rem_after: i32 = avail - @as(i32, @intCast(mlen)) - 1;
            const len2_limit: i32 = if (nice_i32 < rem_after) nice_i32 else rem_after;
            const len2: u32 = _.lz.getMatchLen2(
                @as(i32, @intCast(mlen)) + 1,
                _.opts[cur].reps[rep],
                len2_limit,
            );

            if (len2 >= @as(u32, @intCast(MATCH_LEN_MIN))) {
                let price: u32 = long_rep_price +
                    _.rep_len_encoder.getPrice(mlen, @intCast(pos_state));
                let next_state: State = _.opts[cur].state;
                next_state.updateLongRep();

                const cur_byte: u32 = @as(u32, _.lz.getByte(@intCast(mlen), 0));
                const match_byte: u32 = @as(u32, _.lz.getByteBackward(0));
                const prev_byte: u32 = @as(u32, _.lz.getByte(@intCast(mlen), 1));
                price += _.literal_encoder.getPrice(
                    &_.coder,
                    cur_byte,
                    match_byte,
                    prev_byte,
                    pos + @as(u32, @intCast(mlen)),
                    next_state,
                );
                next_state.updateLiteral();

                const next_pos_state: u32 = (pos + @as(u32, @intCast(mlen)) + 1) & _.coder.pos_mask;
                price += _.getLongRepAndLenPrice(0, len2, next_state, next_pos_state);

                const target: usize = cur + mlen + 1 + @as(usize, @intCast(len2));
                while (_.opt_end < target) {
                    _.opt_end += 1;
                    _.opts[_.opt_end].reset();
                }
                if (price < _.opts[target].price) {
                    _.opts[target].set3(price, cur, @intCast(rep), mlen, 0);
                }
            }

            rep += 1;
        }

        return start_len;
    }

    /// Evaluates normal match transitions (and match + literal + rep0) at `opt_cur`.
    fn calcNormalMatchPrices(
        *_,
        pos: u32,
        pos_state: u32,
        avail: i32,
        any_match_price: u32,
        start_len: u32,
    ) {
        const cur: usize = _.opt_cur;
        let matches = _.lz.matchesMut();
        if (matches.count == 0) return;

        const last_idx: usize = @intCast(matches.count - 1);
        if (@as(i32, @intCast(matches.len[last_idx])) > avail) {
            matches.count = 0;
            while (@as(i32, @intCast(matches.len[@as(usize, @intCast(matches.count))])) < avail) {
                matches.count += 1;
            }
            const c_idx: usize = @intCast(matches.count);
            matches.len[c_idx] = @intCast(avail);
            matches.count += 1;
        }

        const adj_last: usize = @intCast(matches.count - 1);
        if (matches.len[adj_last] < start_len) {
            return;
        }

        const max_opt_target: usize = cur + @as(usize, @intCast(matches.len[adj_last]));
        while (_.opt_end < max_opt_target) {
            _.opt_end += 1;
            _.opts[_.opt_end].reset();
        }

        const normal_match_price: u32 = _.getNormalMatchPrice(any_match_price, _.opts[cur].state);
        const m_count: usize = @intCast(matches.count);

        let m_idx: usize = 0;
        while (m_idx < m_count and start_len > matches.len[m_idx]) {
            m_idx += 1;
        }
        if (m_idx >= m_count) return;

        let len: u32 = start_len;
        const nice_i32: i32 = @intCast(_.data.nice_len);

        while (true) {
            const dist: i32 = matches.dist[m_idx];
            const dist_u32: u32 = @bitCast(dist);
            const match_and_len_price: u32 = _.getMatchAndLenPrice(
                normal_match_price,
                dist_u32,
                len,
                pos_state,
            );
            const len_u: usize = @intCast(len);
            if (match_and_len_price < _.opts[cur + len_u].price) {
                _.opts[cur + len_u].set1(
                    match_and_len_price,
                    cur,
                    dist + @as(i32, @intCast(REPS)),
                );
            }

            if (len != matches.len[m_idx]) {
                len += 1;
                continue;
            }

            // Try match + literal + rep0.
            const rem_after: i32 = avail - @as(i32, @intCast(len)) - 1;
            const len2_limit: i32 = if (nice_i32 < rem_after) nice_i32 else rem_after;
            const len2: u32 = _.lz.getMatchLen2(@as(i32, @intCast(len)) + 1, dist, len2_limit);

            if (len2 >= @as(u32, @intCast(MATCH_LEN_MIN))) {
                let next_state: State = _.opts[cur].state;
                next_state.updateMatch();

                const cur_byte: u32 = @as(u32, _.lz.getByte(@intCast(len), 0));
                const match_byte: u32 = @as(u32, _.lz.getByteBackward(0));
                const prev_byte: u32 = @as(u32, _.lz.getByte(@intCast(len), 1));
                let price: u32 = match_and_len_price +
                    _.literal_encoder.getPrice(
                        &_.coder,
                        cur_byte,
                        match_byte,
                        prev_byte,
                        pos + len,
                        next_state,
                    );
                next_state.updateLiteral();

                const next_pos_state: u32 = (pos + len + 1) & _.coder.pos_mask;
                price += _.getLongRepAndLenPrice(0, len2, next_state, next_pos_state);

                const target: usize = cur + len_u + 1 + @as(usize, @intCast(len2));
                while (_.opt_end < target) {
                    _.opt_end += 1;
                    _.opts[_.opt_end].reset();
                }
                if (price < _.opts[target].price) {
                    _.opts[target].set3(
                        price,
                        cur,
                        dist + @as(i32, @intCast(REPS)),
                        len_u,
                        0,
                    );
                }
            }

            m_idx += 1;
            if (m_idx == m_count) {
                break;
            }
            len += 1;
        }
    }

    /// Runs the 4096-node DP optimal parser or returns the next precomputed symbol.
    fn getNextSymbolNormal(*_): u32 {
        if (_.opt_cur < _.opt_end) {
            const len: usize = _.opts[_.opt_cur].opt_prev - _.opt_cur;
            _.opt_cur = _.opts[_.opt_cur].opt_prev;
            _.data.back = _.opts[_.opt_cur].back_prev;
            return @intCast(len);
        }

        _.opt_cur = 0;
        _.opt_end = 0;
        _.data.back = -1;

        if (_.data.read_ahead == -1) {
            _.findMatches();
        }

        const raw_avail: i32 = _.lz.getAvail();
        const max_l: i32 = @intCast(MATCH_LEN_MAX);
        let avail: i32 = if (raw_avail < max_l) raw_avail else max_l;
        if (avail < @as(i32, @intCast(MATCH_LEN_MIN))) {
            return 1;
        }

        // Measure all 4 repeat-match lengths.
        let rep_best: usize = 0;
        let rep_lens: [REPS]i32 = [0; REPS];
        let rep: usize = 0;
        while (rep < REPS) {
            const rlen: i32 = @intCast(_.lz.getMatchLen(_.coder.reps[rep], avail));
            if (rlen < @as(i32, @intCast(MATCH_LEN_MIN))) {
                rep_lens[rep] = 0;
            } else {
                rep_lens[rep] = rlen;
                if (rlen > rep_lens[rep_best]) {
                    rep_best = rep;
                }
            }
            rep += 1;
        }

        // Early exit if the longest repeat match reaches nice_len.
        if (rep_lens[rep_best] >= @as(i32, @intCast(_.data.nice_len))) {
            _.data.back = @intCast(rep_best);
            _.skip(@as(usize, @intCast(rep_lens[rep_best] - 1)));
            return @intCast(rep_lens[rep_best]);
        }

        // Check longest normal match from match finder.
        let main_len: usize = 0;
        const matches = _.lz.matchesMut();
        if (matches.count > 0) {
            const last_i: usize = @intCast(matches.count - 1);
            main_len = @intCast(matches.len[last_i]);
            const main_dist: i32 = matches.dist[last_i];
            if (main_len >= _.data.nice_len) {
                _.data.back = main_dist + @as(i32, @intCast(REPS));
                _.skip(main_len - 1);
                return @intCast(main_len);
            }
        }

        const cur_byte: u32 = @as(u32, _.lz.getByteBackward(0));
        const match_byte: u32 = @as(u32, _.lz.getByteBackward(_.coder.reps[0] + 1));

        if (main_len < MATCH_LEN_MIN and
            cur_byte != match_byte and
            rep_lens[rep_best] < @as(i32, @intCast(MATCH_LEN_MIN)))
        {
            return 1;
        }

        let pos: u32 = @bitCast(_.lz.getPos());
        let pos_state: u32 = pos & _.coder.pos_mask;

        // Price of encoding byte 0 as a literal.
        const prev_byte: u32 = @as(u32, _.lz.getByteBackward(1));
        const literal_price: u32 = _.literal_encoder.getPrice(
            &_.coder,
            cur_byte,
            match_byte,
            prev_byte,
            pos,
            _.coder.state,
        );
        _.opts[1].set1(literal_price, 0, -1);

        let any_match_price: u32 = _.getAnyMatchPrice(_.coder.state, pos_state);
        let any_rep_price: u32 = _.getAnyRepPrice(any_match_price, _.coder.state);

        if (match_byte == cur_byte) {
            const short_rep_price: u32 = _.getShortRepPrice(any_rep_price, _.coder.state, pos_state);
            if (short_rep_price < _.opts[1].price) {
                _.opts[1].set1(short_rep_price, 0, 0);
            }
        }

        const rep_best_u: usize = @intCast(rep_lens[rep_best]);
        _.opt_end = if (main_len > rep_best_u) main_len else rep_best_u;
        if (_.opt_end < MATCH_LEN_MIN) {
            _.data.back = _.opts[1].back_prev;
            return 1;
        }

        _.updatePrices();
        _.opts[0].state = _.coder.state;
        _.opts[0].reps = _.coder.reps;

        let ri: usize = _.opt_end;
        while (ri >= MATCH_LEN_MIN) {
            _.opts[ri].reset();
            ri -= 1;
        }

        // Seed DP table with repeated matches at position 0.
        rep = 0;
        while (rep < REPS) {
            if (rep_lens[rep] >= @as(i32, @intCast(MATCH_LEN_MIN))) {
                const long_rep_price: u32 = _.getLongRepPrice(
                    any_rep_price,
                    @intCast(rep),
                    _.coder.state,
                    pos_state,
                );
                let rlen_u: usize = @intCast(rep_lens[rep]);
                while (rlen_u >= MATCH_LEN_MIN) {
                    const price: u32 = long_rep_price +
                        _.rep_len_encoder.getPrice(rlen_u, @intCast(pos_state));
                    if (price < _.opts[rlen_u].price) {
                        _.opts[rlen_u].set1(price, 0, @intCast(rep));
                    }
                    rlen_u -= 1;
                }
            }
            rep += 1;
        }

        // Seed DP table with normal matches longer than rep0 at position 0.
        const min_l_i32: i32 = @intCast(MATCH_LEN_MIN);
        let len_i32: i32 = if (rep_lens[0] + 1 > min_l_i32) rep_lens[0] + 1 else min_l_i32;
        if (len_i32 <= @as(i32, @intCast(main_len))) {
            const normal_match_price: u32 = _.getNormalMatchPrice(any_match_price, _.coder.state);
            const m_ptr = _.lz.matchesMut();
            const m_cnt: usize = @intCast(m_ptr.count);
            let mi: usize = 0;
            while (mi < m_cnt and len_i32 > @as(i32, @intCast(m_ptr.len[mi]))) {
                mi += 1;
            }
            while (mi < m_cnt) {
                const dist: i32 = m_ptr.dist[mi];
                const price: u32 = _.getMatchAndLenPrice(
                    normal_match_price,
                    @bitCast(dist),
                    @intCast(len_i32),
                    pos_state,
                );
                const lu: usize = @intCast(len_i32);
                if (price < _.opts[lu].price) {
                    _.opts[lu].set1(price, 0, dist + @as(i32, @intCast(REPS)));
                }
                if (len_i32 == @as(i32, @intCast(m_ptr.len[mi]))) {
                    mi += 1;
                    if (mi == m_cnt) break;
                }
                len_i32 += 1;
            }
        }

        const max_opt_avail: i32 = @as(i32, @intCast(OPTS_COUNT)) - 1;
        const cur_avail: i32 = _.lz.getAvail();
        avail = if (cur_avail < max_opt_avail) cur_avail else max_opt_avail;

        // Forward DP relaxation loop.
        while (true) {
            _.opt_cur += 1;
            if (_.opt_cur >= _.opt_end) {
                break;
            }

            _.findMatches();
            const next_m = _.lz.matchesMut();
            if (next_m.count > 0) {
                const nl_idx: usize = @intCast(next_m.count - 1);
                if (@as(usize, @intCast(next_m.len[nl_idx])) >= _.data.nice_len) {
                    break;
                }
            }

            avail -= 1;
            pos += 1;
            pos_state = pos & _.coder.pos_mask;

            _.updateOptStateAndReps();
            any_match_price = _.opts[_.opt_cur].price +
                _.getAnyMatchPrice(_.opts[_.opt_cur].state, pos_state);
            any_rep_price = _.getAnyRepPrice(any_match_price, _.opts[_.opt_cur].state);

            _.calc1BytePrices(pos, pos_state, avail, any_rep_price);

            if (avail >= @as(i32, @intCast(MATCH_LEN_MIN))) {
                const start_len: usize = _.calcLongRepPrices(pos, pos_state, avail, any_rep_price);
                if (_.lz.matchesMut().count > 0) {
                    _.calcNormalMatchPrices(
                        pos,
                        pos_state,
                        avail,
                        any_match_price,
                        @intCast(start_len),
                    );
                }
            }
        }

        return @intCast(_.convertOpts());
    }
}

// ============================================================================
// LzmaWriter (Streaming .lzma Alone & Raw LZMA1 Compressor)
// ============================================================================

/// Single-threaded streaming LZMA1 compressor (`lzma_rust2::LzmaWriter`).
///
/// Supports both standard `.lzma` files (13-byte header: 1-byte props + 4-byte LE
/// dictionary size + 8-byte LE uncompressed size) and raw headerless LZMA1 streams.
pub struct LzmaWriter {
    pub allocator: std.mem.Allocator,
    pub rc: RangeEncoder,
    pub lzma: LzmaEncoder,
    pub use_end_marker: bool,
    pub current_uncompressed_size: u64,
    pub expected_uncompressed_size: u64?,
    pub props_byte: u8,
    pub finished: bool,

    /// Creates a new `LzmaWriter` with full control over header, end-of-payload marker,
    /// and expected uncompressed size.
    pub static fn init(
        allocator: std.mem.Allocator,
        options: LzmaOptions,
        use_header: bool,
        use_end_marker: bool,
        expected_uncompressed_size: u64?,
    ): !LzmaWriter {
        try options.validate();

        let lzma = try LzmaEncoder.init(
            allocator,
            options.mode,
            options.lc,
            options.lp,
            options.pb,
            options.mf,
            options.depth_limit,
            options.dict_size,
            @intCast(options.nice_len),
        );
        errdefer lzma.deinit();

        if (pdict := options.preset_dict) {
            if (pdict.len > 0) {
                if (use_header) {
                    return LzmaErrorSet.UnsupportedProperties;
                }
                lzma.lz.setPresetDict(options.dict_size, pdict);
            }
        }

        let rc = RangeEncoder.init(allocator);
        errdefer rc.deinit();

        const props_val: u8 = options.getProps();
        if (use_header) {
            let hdr: [LZMA_HEADER_SIZE]u8 = [0; LZMA_HEADER_SIZE];
            hdr[0] = props_val;
            * = writeU32LE(hdr[1..5], 0, options.dict_size);
            let exp_sz: u64 = LZMA_UNKNOWN_SIZE;
            if (sz := expected_uncompressed_size) {
                exp_sz = sz;
            }
            * = writeU64LE(hdr[5..13], 0, exp_sz);
            try rc.out.appendSlice(allocator, &hdr);
        }

        return LzmaWriter {
            allocator: allocator,
            rc: rc,
            lzma: lzma,
            use_end_marker: use_end_marker,
            current_uncompressed_size: 0,
            expected_uncompressed_size: expected_uncompressed_size,
            props_byte: props_val,
            finished: false,
        };
    }

    /// Creates a new `LzmaWriter` that emits a standard 13-byte `.lzma` header.
    /// Automatically enables the end-of-payload marker when `input_size == null`.
    pub static fn initUseHeader(
        allocator: std.mem.Allocator,
        options: LzmaOptions,
        input_size: u64?,
    ): !LzmaWriter {
        return try LzmaWriter.init(allocator, options, true, input_size == null, input_size);
    }

    /// Creates a new raw `LzmaWriter` without a `.lzma` header.
    pub static fn initNoHeader(
        allocator: std.mem.Allocator,
        options: LzmaOptions,
        use_end_marker: bool,
    ): !LzmaWriter {
        return try LzmaWriter.init(allocator, options, false, use_end_marker, null);
    }

    /// Releases all buffers owned by this writer.
    pub fn deinit(*_) {
        _.rc.deinit();
        _.lzma.deinit();
    }

    /// Returns the 1-byte LZMA properties value (`(pb * 5 + lp) * 9 + lc`).
    pub fn props(): u8 {
        return _.props_byte;
    }

    /// Returns the number of uncompressed input bytes accepted so far.
    pub fn getUncompressedSize(): u64 {
        return _.current_uncompressed_size;
    }

    /// Returns the compressed bytes emitted so far.
    pub fn bytes(): []const u8 {
        return _.rc.bytes();
    }

    /// Compresses `buf` into the LZMA stream.
    pub fn write(*_, buf: []const u8): !usize {
        if (_.finished) {
            return LzmaErrorSet.InvalidInput;
        }
        if (exp := _.expected_uncompressed_size) {
            if (exp < _.current_uncompressed_size + @as(u64, @intCast(buf.len))) {
                return LzmaErrorSet.InvalidInput;
            }
        }
        _.current_uncompressed_size += @as(u64, @intCast(buf.len));

        let rem: usize = buf.len;
        let off: usize = 0;
        while (rem > 0) {
            const used: usize = _.lzma.lz.fillWindow(buf[off..]);
            off += used;
            rem -= used;
            try _.lzma.encodeForLzma1(&_.rc);
        }
        return off;
    }

    /// Finishes encoding, flushes the range coder, and keeps output accessible via `bytes()`.
    pub fn finish(*_): !void {
        if (_.finished) return;
        if (exp := _.expected_uncompressed_size) {
            if (exp != _.current_uncompressed_size) {
                return LzmaErrorSet.InvalidInput;
            }
        }
        _.lzma.lz.setFinishing();
        try _.lzma.encodeForLzma1(&_.rc);
        if (_.use_end_marker) {
            try _.lzma.encodeLzma1EndMarker(&_.rc);
        }
        try _.rc.finish();
        _.finished = true;
    }

    /// Finishes encoding and returns a newly allocated owned copy of the compressed stream.
    pub fn finishAlloc(*_, out_allocator: std.mem.Allocator): ![]u8 {
        try _.finish();
        return try out_allocator.dupe(u8, _.rc.bytes());
    }
}

// ============================================================================
// One-Shot LZMA Compression Helpers
// ============================================================================

/// Compresses `input` into a newly allocated `.lzma` stream (with 13-byte header
/// and exact uncompressed size). Caller owns the returned slice.
pub fn encodeLzmaAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: LzmaOptions,
): ![]u8 {
    let writer = try LzmaWriter.initUseHeader(
        allocator,
        options,
        @as(u64, @intCast(input.len)),
    );
    defer writer.deinit();

    * = try writer.write(input);
    return try writer.finishAlloc(allocator);
}

/// Compresses `input` into a newly allocated raw LZMA1 stream (without a 13-byte header).
/// Caller owns the returned slice.
pub fn encodeLzmaRawAlloc(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: LzmaOptions,
    use_end_marker: bool,
): ![]u8 {
    let writer = try LzmaWriter.initNoHeader(allocator, options, use_end_marker);
    defer writer.deinit();

    * = try writer.write(input);
    return try writer.finishAlloc(allocator);
}

export {
    LOW_SYMBOLS,
    MID_SYMBOLS,
    HIGH_SYMBOLS,
    LZMA2_UNCOMPRESSED_LIMIT,
    LZMA2_COMPRESSED_LIMIT,
    OPTS_COUNT,
    FAST_EXTRA_SIZE_BEFORE,
    FAST_EXTRA_SIZE_AFTER,
    NORMAL_EXTRA_SIZE_BEFORE,
    NORMAL_EXTRA_SIZE_AFTER,
    OPTIMUM_INFINITY_PRICE,
    PRESET_DICT_SIZES,
    PRESET_DEPTH_LIMITS,
    LC_DEFAULT,
    LP_DEFAULT,
    PB_DEFAULT,
    NICE_LEN_MIN,
    NICE_LEN_MAX,
    LZMA_HEADER_SIZE,
    LZMA_UNKNOWN_SIZE,
    EncodeMode,
    LzmaOptions,
    RangeEncoderCheckpoint,
    LzmaCoder,
    LengthEncoder,
    LiteralEncoder,
    Optimum,
    LzmaEncData,
    LzmaEncoder,
    LzmaWriter,
    encodeLzmaAlloc,
    encodeLzmaRawAlloc,
};
