// lzma-rust2/src/state.cp
// LZMA 12-state machine, probability constants, and property codecs
// matching crates.io/lzma-rust2@0.26.0 (src/state.rs & src/lib.rs).

import { LzmaErrorSet } from "./error.cp";

pub const STATES: usize = 12;
pub const LIT_STATES: usize = 7;

pub const POS_STATES_MAX: usize = 16;
pub const MATCH_LEN_MIN: usize = 2;
pub const MATCH_LEN_MAX: usize = MATCH_LEN_MIN + 8 + 8 + 256 - 1; // 273

pub const DIST_STATES: usize = 4;
pub const DIST_SLOTS: usize = 64;
pub const DIST_MODEL_START: usize = 4;
pub const DIST_MODEL_END: usize = 14;
pub const FULL_DISTANCES: usize = 128; // 1 << (DIST_MODEL_END / 2)

pub const ALIGN_BITS: usize = 4;
pub const ALIGN_SIZE: usize = 16;
pub const ALIGN_MASK: usize = ALIGN_SIZE - 1;

pub const REPS: usize = 4;

pub const LC_MAX: u32 = 8;
pub const LP_MAX: u32 = 4;
pub const PB_MAX: u32 = 4;
pub const LC_LP_MAX: u32 = 4;

pub const DICT_SIZE_MIN: u32 = 4096;
pub const DICT_SIZE_MAX: u32 = 1073741824;
pub const DEFAULT_DICT_SIZE: u32 = 8 * 1024 * 1024;

pub const LZMA2_UNCOMPRESSED_MAX: usize = 65536;
pub const LZMA2_COMPRESSED_MAX: usize = 65536;

pub const BIT_MODEL_TOTAL_BITS: u32 = 11;
pub const BIT_MODEL_TOTAL: u16 = 2048;
pub const PROB_INIT: u16 = 1024;
pub const MOVE_BITS: u32 = 5;

const LIT_LIT: u8 = 0;
const MATCH_LIT_LIT: u8 = 1;
const REP_LIT_LIT: u8 = 2;
const SHORTREP_LIT_LIT: u8 = 3;
const MATCH_LIT: u8 = 4;
const REP_LIT: u8 = 5;
const SHORTREP_LIT: u8 = 6;
const LIT_MATCH: u8 = 7;
const LIT_LONGREP: u8 = 8;
const LIT_SHORTREP: u8 = 9;
const NONLIT_MATCH: u8 = 10;
const NONLIT_REP: u8 = 11;

/// LZMA 12-state context FSM (`lzma_rust2::state::State`).
pub struct State {
    pub state: u8,

    pub static fn init(): State {
        return State { state: LIT_LIT };
    }

    pub static fn fromU8(s: u8): State {
        return State { state: s };
    }

    pub fn reset(*_) {
        _.state = LIT_LIT;
    }

    pub fn get(): usize {
        return _.state as usize;
    }

    pub fn updateLiteral(*_) {
        if (_.state <= SHORTREP_LIT_LIT) {
            _.state = LIT_LIT;
        } else if (_.state <= LIT_SHORTREP) {
            _.state -= 3;
        } else {
            _.state -= 6;
        }
    }

    pub fn updateMatch(*_) {
        _.state = if (_.state < LIT_STATES) LIT_MATCH else NONLIT_MATCH;
    }

    pub fn updateLongRep(*_) {
        _.state = if (_.state < LIT_STATES) LIT_LONGREP else NONLIT_REP;
    }

    pub fn updateShortRep(*_) {
        _.state = if (_.state < LIT_STATES) LIT_SHORTREP else NONLIT_REP;
    }

    pub fn isLiteral(): bool {
        return _.state < LIT_STATES;
    }
}

/// Maps a match length to its distance state index (0..3).
pub fn getDistState(len: usize): usize {
    if (len < DIST_STATES + MATCH_LEN_MIN) {
        return len - MATCH_LEN_MIN;
    }
    return DIST_STATES - 1;
}

/// Decoded LZMA property triple `(lc, lp, pb)`.
pub struct LzmaProps {
    pub lc: u32,
    pub lp: u32,
    pub pb: u32,

    pub static fn fromByte(prop: u8): !LzmaProps {
        if (prop > (4 * 5 + 4) * 9 + 8) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        let p: u32 = prop as u32;
        const pb = p / 45;
        p -= pb * 45;
        const lp = p / 9;
        const lc = p - lp * 9;
        if (lc + lp > LC_LP_MAX or pb > PB_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        return LzmaProps { lc: lc, lp: lp, pb: pb };
    }

    pub fn toByte(): !u8 {
        if (_.lc + _.lp > LC_LP_MAX or _.pb > PB_MAX) {
            return LzmaErrorSet.UnsupportedProperties;
        }
        return ((_.pb * 5 + _.lp) * 9 + _.lc) as u8;
    }
}

/// Decodes an LZMA2 1-byte dictionary size property (`0..=40`) into bytes.
pub fn decodeLzma2DictSize(prop: u8): !u32 {
    if (prop > 40) return LzmaErrorSet.UnsupportedProperties;
    if (prop == 40) return 0xFFFFFFFF;
    const base: u32 = 2 | ((prop & 1) as u32);
    const shift: u5 = @intCast((prop / 2) + 11);
    return base << shift;
}

/// Encodes a dictionary size in bytes into an LZMA2 1-byte property (`0..=40`).
pub fn encodeLzma2DictSize(dict_size: u32): u8 {
    if (dict_size <= 4096) return 0;
    let p: u8 = 0;
    while (p < 40) {
        const d = decodeLzma2DictSize(p) catch 0xFFFFFFFF;
        if (d >= dict_size) return p;
        p += 1;
    }
    return 40;
}

/// Resets a slice of probability entries to `PROB_INIT` (1024).
pub fn initProbs(probs: []u16) {
    let i: usize = 0;
    while (i < probs.len) {
        probs[i] = PROB_INIT;
        i += 1;
    }
}

export {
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
    LC_LP_MAX,
    DICT_SIZE_MIN,
    DICT_SIZE_MAX,
    DEFAULT_DICT_SIZE,
    LZMA2_UNCOMPRESSED_MAX,
    LZMA2_COMPRESSED_MAX,
    BIT_MODEL_TOTAL_BITS,
    BIT_MODEL_TOTAL,
    PROB_INIT,
    MOVE_BITS,
    State,
    getDistState,
    LzmaProps,
    decodeLzma2DictSize,
    encodeLzma2DictSize,
    initProbs,
};
