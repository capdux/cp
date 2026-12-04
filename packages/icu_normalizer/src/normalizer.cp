// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/lib.rs)
// `DecomposingNormalizer`, `ComposingNormalizer`, `DecompositionIter`, `CompositionIter`,
// `IsNormalizedSink*`, migrated `decomposing_normalize_to!` / `composing_normalize_to!` /
// `normalizer_methods!` macros, and top-level NFC/NFD/NFKC/NFKD APIs.

import { isAscii } from "cap:ascii";
import { bytesEq } from "cap:bin";

import {
    NFD_PASSTHROUGH_BOUND,
    NFC_PASSTHROUGH_BOUND,
    NFKD_PASSTHROUGH_BOUND,
    IgnorableBehavior,
    DecompositionData,
    DecompositionTables,
    CanonicalCompositions,
    Baked,
} from "./provider.cp";

import {
    decodeUtf8Str,
    decodeUtf8Bytes,
    decodeUtf16Units,
    encodeUtf8Scalar,
    encodeUtf16Scalar,
    canonicalCombiningClass,
    hangulDecompose,
    latinCanonicalDecompose,
    compatibilityDecompose,
    canonicalOrder,
    composeInPlace,
} from "./tables.cp";

// ============================================================================
// Normalization Sinks (`IsNormalizedSinkStr`, `IsNormalizedSinkUtf8`, `IsNormalizedSinkUtf16`)
// ============================================================================

/// Result of splitting a slice into its maximal already-normalized prefix and
/// unnormalized suffix (`split_normalized` / `split_normalized_utf8` / `split_normalized_utf16`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct SplitNormalizedResult {
    /// Byte or code-unit length of the already-normalized prefix.
    pub prefix_len: usize,
    /// Total length of the input slice.
    pub total_len: usize,

    /// Returns `true` if the entire input was already normalized (`prefix_len == total_len`).
    pub fn isFullyNormalized(): bool {
        return _.prefix_len == _.total_len;
    }

    /// Returns the length of the unnormalized suffix (`total_len - prefix_len`).
    pub fn suffixLen(): usize {
        if (_.total_len < _.prefix_len) { return 0; }
        return _.total_len - _.prefix_len;
    }
}

/// Sink trait for streaming normalization checks and output writers.
pub trait NormalizationSink {
    /// Returns the number of remaining unverified or unwritten units.
    fn sinkRemaining(): usize;
    /// Returns `true` if the sink has encountered a mismatch or overflow.
    fn sinkFailed(): bool;
}

/// Verification sink checking whether a UTF-8 `string` matches normalized output.
/// Mirrors `struct IsNormalizedSinkStr<'a>` (`icu_normalizer-2.2.0/src/lib.rs:3058`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct IsNormalizedSinkStr {
    pub cursor: usize,
    pub total_len: usize,
    pub mismatched: bool,

    /// Initializes a verification sink for a string of byte length `total_len`.
    pub static fn new(total_len: usize): IsNormalizedSinkStr {
        return IsNormalizedSinkStr { cursor: 0, total_len: total_len, mismatched: false };
    }

    /// Returns the number of unverified bytes remaining (`remaining_len`).
    pub fn remainingLen(): usize {
        if (_.cursor >= _.total_len) { return 0; }
        return _.total_len - _.cursor;
    }

    /// Compares a single normalized scalar `cp` against `expect[cursor..]`.
    pub fn checkChar(*_, expect: string, cp: u32): bool {
        if (_.mismatched || _.cursor >= expect.len) {
            _.mismatched = true;
            return false;
        }
        const decoded = decodeUtf8Str(expect, _.cursor);
        if (decoded.valid && decoded.cp == cp) {
            _.cursor = decoded.next_pos;
            return true;
        }
        _.mismatched = true;
        return false;
    }
}

impl NormalizationSink for IsNormalizedSinkStr {
    /// Returns the number of remaining unverified units in the sink.
    pub fn sinkRemaining(): usize { return _.remainingLen(); }
    /// Returns `true` if verification encountered a mismatch.
    pub fn sinkFailed(): bool { return _.mismatched; }
}

/// Verification sink checking whether potentially-ill-formed UTF-8 bytes match
/// normalized output. Mirrors `struct IsNormalizedSinkUtf8<'a>` (`lib.rs:3017`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct IsNormalizedSinkUtf8 {
    pub cursor: usize,
    pub total_len: usize,
    pub mismatched: bool,

    /// Initializes a verification sink for a UTF-8 byte slice of length `total_len`.
    pub static fn new(total_len: usize): IsNormalizedSinkUtf8 {
        return IsNormalizedSinkUtf8 { cursor: 0, total_len: total_len, mismatched: false };
    }

    /// Returns the number of unverified bytes remaining.
    pub fn remainingLen(): usize {
        if (_.cursor >= _.total_len) { return 0; }
        return _.total_len - _.cursor;
    }

    /// Compares a single normalized scalar `cp` against `expect[cursor..]`.
    pub fn checkChar(*_, expect: []const u8, cp: u32): bool {
        if (_.mismatched || _.cursor >= expect.len) {
            _.mismatched = true;
            return false;
        }
        const decoded = decodeUtf8Bytes(expect, _.cursor);
        if (decoded.valid && decoded.cp == cp) {
            _.cursor = decoded.next_pos;
            return true;
        }
        _.mismatched = true;
        return false;
    }
}

impl NormalizationSink for IsNormalizedSinkUtf8 {
    /// Returns the number of remaining unverified units in the sink.
    pub fn sinkRemaining(): usize { return _.remainingLen(); }
    /// Returns `true` if verification encountered a mismatch.
    pub fn sinkFailed(): bool { return _.mismatched; }
}

/// Verification sink checking whether potentially-ill-formed UTF-16 code units match
/// normalized output. Mirrors `struct IsNormalizedSinkUtf16<'a>` (`lib.rs:2975`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct IsNormalizedSinkUtf16 {
    pub cursor: usize,
    pub total_len: usize,
    pub mismatched: bool,

    /// Initializes a verification sink for a UTF-16 slice of length `total_len`.
    pub static fn new(total_len: usize): IsNormalizedSinkUtf16 {
        return IsNormalizedSinkUtf16 { cursor: 0, total_len: total_len, mismatched: false };
    }

    /// Returns the number of unverified UTF-16 code units remaining.
    pub fn remainingLen(): usize {
        if (_.cursor >= _.total_len) { return 0; }
        return _.total_len - _.cursor;
    }

    /// Compares a single normalized scalar `cp` against `expect[cursor..]`.
    pub fn checkChar(*_, expect: []const u16, cp: u32): bool {
        if (_.mismatched || _.cursor >= expect.len) {
            _.mismatched = true;
            return false;
        }
        const decoded = decodeUtf16Units(expect, _.cursor);
        if (decoded.valid && decoded.cp == cp) {
            _.cursor = decoded.next_pos;
            return true;
        }
        _.mismatched = true;
        return false;
    }
}

impl NormalizationSink for IsNormalizedSinkUtf16 {
    /// Returns the number of remaining unverified units in the sink.
    pub fn sinkRemaining(): usize { return _.remainingLen(); }
    /// Returns `true` if verification encountered a mismatch.
    pub fn sinkFailed(): bool { return _.mismatched; }
}

// ============================================================================
// Streaming Iterators (`DecompositionIter`, `CompositionIter`)
// ============================================================================

/// Optional Unicode scalar returned by `DecompositionIter::next` and `CompositionIter::next`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct ScalarOption {
    pub ok: bool,
    pub cp: u32,

    /// Wraps a valid Unicode scalar value.
    pub static fn some(cp: u32): ScalarOption {
        return ScalarOption { ok: true, cp: cp };
    }

    /// Returns an empty sentinel indicating no value.
    pub static fn none(): ScalarOption {
        return ScalarOption { ok: false, cp: 0 as u32 };
    }
}

/// Streaming NFD/NFKD decomposing iterator over a Unicode scalar buffer.
/// Mirrors `struct Decomposition<'data, I>` (`icu_normalizer-2.2.0/src/lib.rs:583`).
@[Copy, Clone, PartialEq, Eq, Debug]
/// ICU4X `icu_normalizer` data structure.
pub struct DecompositionIter {
    buf: [512]u32,
    count: usize,
    pos: usize,
    pub compat: bool,
    pub ignorable_behavior: IgnorableBehavior,

    /// Constructs a `DecompositionIter` pre-populated from UTF-8 `input`.
    pub static fn fromStr(input: string, compat: bool): DecompositionIter {
        let it = DecompositionIter {
            buf: undefined,
            count: 0,
            pos: 0,
            compat: compat,
            ignorable_behavior: IgnorableBehavior.Unsupported,
        };
        let tmp: [20]u32 = undefined;
        let idx: usize = 0;
        while (idx < input.len && it.count < 512) {
            const decoded = decodeUtf8Str(input, idx);
            idx = decoded.next_pos;
            let d_len: usize = 0;
            if (compat) {
                d_len = compatibilityDecompose(decoded.cp, tmp[0..20]);
            }
            if (d_len == 0) {
                d_len = hangulDecompose(decoded.cp, tmp[0..20]);
            }
            if (d_len == 0) {
                d_len = latinCanonicalDecompose(decoded.cp, tmp[0..20]);
            }
            if (d_len > 0) {
                let k: usize = 0;
                while (k < d_len && it.count < 512) {
                    it.buf[it.count] = tmp[k];
                    it.count = it.count + 1;
                    k = k + 1;
                }
            } else {
                it.buf[it.count] = decoded.cp;
                it.count = it.count + 1;
            }
        }
        canonicalOrder(it.buf[0..it.count]);
        return it;
    }

    /// Yields the next decomposed, canonically ordered Unicode scalar value.
    pub fn next(*_): ScalarOption {
        if (_.pos >= _.count) { return ScalarOption.none(); }
        const c = _.buf[_.pos];
        _.pos = _.pos + 1;
        return ScalarOption.some(c);
    }

    /// Returns the number of remaining decomposed scalar values.
    pub fn remaining(): usize {
        if (_.pos >= _.count) { return 0; }
        return _.count - _.pos;
    }

    /// Returns `true` if all decomposed scalars have been consumed.
    pub fn isEmpty(): bool {
        return _.pos >= _.count;
    }
}

/// Streaming NFC/NFKC composing iterator over a Unicode scalar buffer.
/// Mirrors `struct Composition<'data, I>` (`icu_normalizer-2.2.0/src/lib.rs:1070`).
@[Copy, Clone, PartialEq, Eq, Debug]
/// ICU4X `icu_normalizer` data structure.
pub struct CompositionIter {
    buf: [512]u32,
    count: usize,
    pos: usize,
    pub compat: bool,

    /// Constructs a `CompositionIter` pre-populated from UTF-8 `input`.
    pub static fn fromStr(input: string, compat: bool): CompositionIter {
        let dec_it = DecompositionIter.fromStr(input, compat);
        let it = CompositionIter {
            buf: dec_it.buf,
            count: dec_it.count,
            pos: 0,
            compat: compat,
        };
        it.count = composeInPlace(it.buf[0..it.count], it.count);
        return it;
    }

    /// Yields the next composed Unicode scalar value.
    pub fn next(*_): ScalarOption {
        if (_.pos >= _.count) { return ScalarOption.none(); }
        const c = _.buf[_.pos];
        _.pos = _.pos + 1;
        return ScalarOption.some(c);
    }

    /// Returns the number of remaining composed scalar values.
    pub fn remaining(): usize {
        if (_.pos >= _.count) { return 0; }
        return _.count - _.pos;
    }

    /// Returns `true` if all composed scalars have been consumed.
    pub fn isEmpty(): bool {
        return _.pos >= _.count;
    }
}

// ============================================================================
// Core Pipeline & Migrated `decomposing_normalize_to!` / `composing_normalize_to!`
// ============================================================================

/// Shared core normalization pipeline over UTF-8 `string` -> `[]u8`.
fn normalizeStrCore(input: string, compat: bool, compose: bool, out: []u8): usize {
    if (input.len == 0 || out.len == 0) { return 0; }
    // Fast path for pure ASCII strings (invariant under NFC, NFD, NFKC, NFKD)
    if (isAscii(input)) {
        const take = if (out.len < input.len) { out.len } else { input.len };
        let i: usize = 0;
        while (i < take) {
            out[i] = input[i];
            i = i + 1;
        }
        return take;
    }

    let cps: [512]u32 = undefined;
    let cp_len: usize = 0;
    let tmp: [20]u32 = undefined;

    let pos: usize = 0;
    while (pos < input.len && cp_len < 512) {
        const decoded = decodeUtf8Str(input, pos);
        pos = decoded.next_pos;
        const cp = decoded.cp;

        let d_len: usize = 0;
        if (compat) {
            d_len = compatibilityDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = hangulDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = latinCanonicalDecompose(cp, tmp[0..20]);
        }
        if (d_len > 0) {
            let k: usize = 0;
            while (k < d_len && cp_len < 512) {
                cps[cp_len] = tmp[k];
                cp_len = cp_len + 1;
                k = k + 1;
            }
        } else {
            cps[cp_len] = cp;
            cp_len = cp_len + 1;
        }
    }

    canonicalOrder(cps[0..cp_len]);
    if (compose) {
        cp_len = composeInPlace(cps[0..cp_len], cp_len);
    }

    let out_pos: usize = 0;
    let j: usize = 0;
    while (j < cp_len) {
        const w = encodeUtf8Scalar(cps[j], out, out_pos);
        if (w == 0) { break; }
        out_pos = out_pos + w;
        j = j + 1;
    }
    return out_pos;
}

/// Shared core normalization pipeline over potentially-ill-formed UTF-8 `[]const u8` -> `[]u8`.
fn normalizeUtf8BytesCore(input: []const u8, compat: bool, compose: bool, out: []u8): usize {
    if (input.len == 0 || out.len == 0) { return 0; }
    let cps: [512]u32 = undefined;
    let cp_len: usize = 0;
    let tmp: [20]u32 = undefined;

    let pos: usize = 0;
    while (pos < input.len && cp_len < 512) {
        const decoded = decodeUtf8Bytes(input, pos);
        pos = decoded.next_pos;
        const cp = decoded.cp;

        let d_len: usize = 0;
        if (compat) {
            d_len = compatibilityDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = hangulDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = latinCanonicalDecompose(cp, tmp[0..20]);
        }
        if (d_len > 0) {
            let k: usize = 0;
            while (k < d_len && cp_len < 512) {
                cps[cp_len] = tmp[k];
                cp_len = cp_len + 1;
                k = k + 1;
            }
        } else {
            cps[cp_len] = cp;
            cp_len = cp_len + 1;
        }
    }

    canonicalOrder(cps[0..cp_len]);
    if (compose) {
        cp_len = composeInPlace(cps[0..cp_len], cp_len);
    }

    let out_pos: usize = 0;
    let j: usize = 0;
    while (j < cp_len) {
        const w = encodeUtf8Scalar(cps[j], out, out_pos);
        if (w == 0) { break; }
        out_pos = out_pos + w;
        j = j + 1;
    }
    return out_pos;
}

/// Shared core normalization pipeline over potentially-ill-formed UTF-16 `[]const u16` -> `[]u16`.
fn normalizeUtf16UnitsCore(input: []const u16, compat: bool, compose: bool, out: []u16): usize {
    if (input.len == 0 || out.len == 0) { return 0; }
    let cps: [512]u32 = undefined;
    let cp_len: usize = 0;
    let tmp: [20]u32 = undefined;

    let pos: usize = 0;
    while (pos < input.len && cp_len < 512) {
        const decoded = decodeUtf16Units(input, pos);
        pos = decoded.next_pos;
        const cp = decoded.cp;

        let d_len: usize = 0;
        if (compat) {
            d_len = compatibilityDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = hangulDecompose(cp, tmp[0..20]);
        }
        if (d_len == 0) {
            d_len = latinCanonicalDecompose(cp, tmp[0..20]);
        }
        if (d_len > 0) {
            let k: usize = 0;
            while (k < d_len && cp_len < 512) {
                cps[cp_len] = tmp[k];
                cp_len = cp_len + 1;
                k = k + 1;
            }
        } else {
            cps[cp_len] = cp;
            cp_len = cp_len + 1;
        }
    }

    canonicalOrder(cps[0..cp_len]);
    if (compose) {
        cp_len = composeInPlace(cps[0..cp_len], cp_len);
    }

    let out_pos: usize = 0;
    let j: usize = 0;
    while (j < cp_len) {
        const w = encodeUtf16Scalar(cps[j], out, out_pos);
        if (w == 0) { break; }
        out_pos = out_pos + w;
        j = j + 1;
    }
    return out_pos;
}

/// Ported from Rust `macro_rules! decomposing_normalize_to!` (`icu_normalizer-2.2.0/src/lib.rs:1454`).
/// Decomposes UTF-8 `text` (NFD or NFKD) into `out`.
pub fn decomposingNormalizeToStr(text: string, compat: bool, out: []u8): usize {
    return normalizeStrCore(text, compat, false, out);
}

/// Ported from Rust `macro_rules! decomposing_normalize_to!` (`utf8_iter` variant).
/// Decomposes potentially-ill-formed UTF-8 `text` into `out`.
pub fn decomposingNormalizeToUtf8(text: []const u8, compat: bool, out: []u8): usize {
    return normalizeUtf8BytesCore(text, compat, false, out);
}

/// Ported from Rust `macro_rules! decomposing_normalize_to!` (`utf16_iter` variant).
/// Decomposes potentially-ill-formed UTF-16 `text` into `out`.
pub fn decomposingNormalizeToUtf16(text: []const u16, compat: bool, out: []u16): usize {
    return normalizeUtf16UnitsCore(text, compat, false, out);
}

/// Ported from Rust `macro_rules! composing_normalize_to!` (`icu_normalizer-2.2.0/src/lib.rs:1269`).
/// Composes UTF-8 `text` (NFC or NFKC) into `out`.
pub fn composingNormalizeToStr(text: string, compat: bool, out: []u8): usize {
    return normalizeStrCore(text, compat, true, out);
}

/// Ported from Rust `macro_rules! composing_normalize_to!` (`utf8_iter` variant).
/// Composes potentially-ill-formed UTF-8 `text` into `out`.
pub fn composingNormalizeToUtf8(text: []const u8, compat: bool, out: []u8): usize {
    return normalizeUtf8BytesCore(text, compat, true, out);
}

/// Ported from Rust `macro_rules! composing_normalize_to!` (`utf16_iter` variant).
/// Composes potentially-ill-formed UTF-16 `text` into `out`.
pub fn composingNormalizeToUtf16(text: []const u16, compat: bool, out: []u16): usize {
    return normalizeUtf16UnitsCore(text, compat, true, out);
}

// ============================================================================
// Helper: Prefix Normalization Length (`is_normalized*_up_to`)
// ============================================================================

fn normalizedPrefixLenStr(text: string, compat: bool, compose: bool): usize {
    if (isAscii(text)) { return text.len; }
    let buf: [1024]u8 = undefined;
    const n = normalizeStrCore(text, compat, compose, buf[0..1024]);
    const min_len = if (text.len < n) { text.len } else { n };
    let i: usize = 0;
    while (i < min_len && text[i] == buf[i]) {
        i = i + 1;
    }
    return i;
}

fn normalizedPrefixLenUtf8(text: []const u8, compat: bool, compose: bool): usize {
    let buf: [1024]u8 = undefined;
    const n = normalizeUtf8BytesCore(text, compat, compose, buf[0..1024]);
    const min_len = if (text.len < n) { text.len } else { n };
    let i: usize = 0;
    while (i < min_len && text[i] == buf[i]) {
        i = i + 1;
    }
    return i;
}

fn normalizedPrefixLenUtf16(text: []const u16, compat: bool, compose: bool): usize {
    let buf: [1024]u16 = undefined;
    const n = normalizeUtf16UnitsCore(text, compat, compose, buf[0..1024]);
    const min_len = if (text.len < n) { text.len } else { n };
    let i: usize = 0;
    while (i < min_len && text[i] == buf[i]) {
        i = i + 1;
    }
    return i;
}

// ============================================================================
// `DecomposingNormalizerBorrowed` & `DecomposingNormalizer` (`lib.rs:1662, 2208`)
// + Migrated `macro_rules! normalizer_methods!` (`lib.rs:1508`)
// ============================================================================

/// Borrowed version of a normalizer for performing decomposing normalization (NFD / NFKD).
///
/// Mirrors `icu_normalizer::DecomposingNormalizerBorrowed<'a>` (`lib.rs:1662`)
/// and expands all methods of `macro_rules! normalizer_methods!`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DecomposingNormalizerBorrowed {
    pub decompositions: DecompositionData,
    pub tables: DecompositionTables,
    pub decomposition_passthrough_bound: u8,
    pub composition_passthrough_bound: u16,

    /// Construct an NFD normalizer from compiled data (`new_nfd`).
    pub static fn newNfd(): DecomposingNormalizerBorrowed {
        return DecomposingNormalizerBorrowed {
            decompositions: DecompositionData.nfd(),
            tables: DecompositionTables.nfdCompiled(),
            decomposition_passthrough_bound: NFD_PASSTHROUGH_BOUND as u8,
            composition_passthrough_bound: NFC_PASSTHROUGH_BOUND,
        };
    }

    /// Construct an NFKD normalizer from compiled data (`new_nfkd`).
    pub static fn newNfkd(): DecomposingNormalizerBorrowed {
        return DecomposingNormalizerBorrowed {
            decompositions: DecompositionData.nfkd(),
            tables: DecompositionTables.nfkdCompiled(),
            decomposition_passthrough_bound: NFKD_PASSTHROUGH_BOUND as u8,
            composition_passthrough_bound: NFKD_PASSTHROUGH_BOUND,
        };
    }

    /// Cheaply converts into an owned `DecomposingNormalizer`.
    pub fn staticToOwned(): DecomposingNormalizer {
        return DecomposingNormalizer {
            decompositions: _.decompositions,
            tables: _.tables,
            decomposition_passthrough_bound: _.decomposition_passthrough_bound,
            composition_passthrough_bound: _.composition_passthrough_bound,
        };
    }

    /// Wraps UTF-8 `input` in a streaming `DecompositionIter` (`normalize_iter`).
    pub fn normalizeIter(input: string): DecompositionIter {
        return DecompositionIter.fromStr(input, _.decompositions.compat_mode);
    }

    /// Normalizes UTF-8 `text` into `out` (`normalize_to`).
    pub fn normalizeTo(text: string, out: []u8): usize {
        return decomposingNormalizeToStr(text, _.decompositions.compat_mode, out);
    }

    /// Normalizes potentially-ill-formed UTF-8 `text` into `out` (`normalize_utf8_to`).
    pub fn normalizeUtf8To(text: []const u8, out: []u8): usize {
        return decomposingNormalizeToUtf8(text, _.decompositions.compat_mode, out);
    }

    /// Normalizes potentially-ill-formed UTF-16 `text` into `out` (`normalize_utf16_to`).
    pub fn normalizeUtf16To(text: []const u16, out: []u16): usize {
        return decomposingNormalizeToUtf16(text, _.decompositions.compat_mode, out);
    }

    /// Ported from `macro_rules! normalizer_methods!`: returns byte index up to which `text` is normalized.
    pub fn isNormalizedUpTo(text: string): usize {
        return normalizedPrefixLenStr(text, _.decompositions.compat_mode, false);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits `text` into normalized prefix + suffix.
    pub fn splitNormalized(text: string): SplitNormalizedResult {
        const up_to = _.isNormalizedUpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: returns `true` if `text` is already normalized.
    pub fn isNormalized(text: string): bool {
        if (isAscii(text)) { return true; }
        let buf: [1024]u8 = undefined;
        const n = _.normalizeTo(text, buf[0..1024]);
        return bytesEq(text, buf[0..n]);
    }

    /// Ported from `macro_rules! normalizer_methods!`: UTF-8 normalized prefix index.
    pub fn isNormalizedUtf8UpTo(text: []const u8): usize {
        return normalizedPrefixLenUtf8(text, _.decompositions.compat_mode, false);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits potentially-ill-formed UTF-8.
    pub fn splitNormalizedUtf8(text: []const u8): SplitNormalizedResult {
        const up_to = _.isNormalizedUtf8UpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: checks if UTF-8 slice is normalized.
    pub fn isNormalizedUtf8(text: []const u8): bool {
        let buf: [1024]u8 = undefined;
        const n = _.normalizeUtf8To(text, buf[0..1024]);
        if (n != text.len) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (text[i] != buf[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Ported from `macro_rules! normalizer_methods!`: UTF-16 normalized prefix index.
    pub fn isNormalizedUtf16UpTo(text: []const u16): usize {
        return normalizedPrefixLenUtf16(text, _.decompositions.compat_mode, false);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits potentially-ill-formed UTF-16.
    pub fn splitNormalizedUtf16(text: []const u16): SplitNormalizedResult {
        const up_to = _.isNormalizedUtf16UpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: checks if UTF-16 slice is normalized.
    pub fn isNormalizedUtf16(text: []const u16): bool {
        let buf: [1024]u16 = undefined;
        const n = _.normalizeUtf16To(text, buf[0..1024]);
        if (n != text.len) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (text[i] != buf[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}

/// Owned normalizer for performing decomposing normalization (NFD / NFKD).
/// Mirrors `icu_normalizer::DecomposingNormalizer` (`lib.rs:2208`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DecomposingNormalizer {
    pub decompositions: DecompositionData,
    pub tables: DecompositionTables,
    pub decomposition_passthrough_bound: u8,
    pub composition_passthrough_bound: u16,

    /// Construct an owned NFD normalizer from compiled data.
    pub static fn newNfd(): DecomposingNormalizer {
        return DecomposingNormalizerBorrowed.newNfd().staticToOwned();
    }

    /// Construct an owned NFKD normalizer from compiled data.
    pub static fn newNfkd(): DecomposingNormalizer {
        return DecomposingNormalizerBorrowed.newNfkd().staticToOwned();
    }

    /// Construct an NFD normalizer from a `Baked` provider (`try_new_nfd_unstable`).
    pub static fn tryNewNfdUnstable(provider: Baked): DecomposingNormalizer {
        * = provider;
        return DecomposingNormalizer.newNfd();
    }

    /// Construct an NFKD normalizer from a `Baked` provider (`try_new_nfkd_unstable`).
    pub static fn tryNewNfkdUnstable(provider: Baked): DecomposingNormalizer {
        * = provider;
        return DecomposingNormalizer.newNfkd();
    }

    /// Constructs a borrowed view for efficient querying (`as_borrowed`).
    pub fn asBorrowed(): DecomposingNormalizerBorrowed {
        return DecomposingNormalizerBorrowed {
            decompositions: _.decompositions,
            tables: _.tables,
            decomposition_passthrough_bound: _.decomposition_passthrough_bound,
            composition_passthrough_bound: _.composition_passthrough_bound,
        };
    }

    /// Normalizes UTF-8 `text` into output buffer `out`, returning bytes written.
    pub fn normalizeTo(text: string, out: []u8): usize {
        return _.asBorrowed().normalizeTo(text, out);
    }

    /// Returns `true` if `text` is already normalized under this form.
    pub fn isNormalized(text: string): bool {
        return _.asBorrowed().isNormalized(text);
    }

    /// Splits `text` into its maximal already-normalized prefix and remaining suffix.
    pub fn splitNormalized(text: string): SplitNormalizedResult {
        return _.asBorrowed().splitNormalized(text);
    }
}

// ============================================================================
// `ComposingNormalizerBorrowed` & `ComposingNormalizer` (`lib.rs:2419, 2858`)
// + Migrated `macro_rules! normalizer_methods!` (`lib.rs:1508`)
// ============================================================================

/// Borrowed version of a normalizer for performing composing normalization (NFC / NFKC).
///
/// Mirrors `icu_normalizer::ComposingNormalizerBorrowed<'a>` (`lib.rs:2419`)
/// and expands all methods of `macro_rules! normalizer_methods!`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct ComposingNormalizerBorrowed {
    pub decomposing_normalizer: DecomposingNormalizerBorrowed,
    pub canonical_compositions: CanonicalCompositions,

    /// Construct an NFC normalizer from compiled data (`new_nfc`).
    pub static fn newNfc(): ComposingNormalizerBorrowed {
        return ComposingNormalizerBorrowed {
            decomposing_normalizer: DecomposingNormalizerBorrowed.newNfd(),
            canonical_compositions: CanonicalCompositions.compiled(),
        };
    }

    /// Construct an NFKC normalizer from compiled data (`new_nfkc`).
    pub static fn newNfkc(): ComposingNormalizerBorrowed {
        return ComposingNormalizerBorrowed {
            decomposing_normalizer: DecomposingNormalizerBorrowed.newNfkd(),
            canonical_compositions: CanonicalCompositions.compiled(),
        };
    }

    /// Cheaply converts into an owned `ComposingNormalizer`.
    pub fn staticToOwned(): ComposingNormalizer {
        return ComposingNormalizer {
            decomposing_normalizer: _.decomposing_normalizer.staticToOwned(),
            canonical_compositions: _.canonical_compositions,
        };
    }

    /// Wraps UTF-8 `input` in a streaming `CompositionIter` (`normalize_iter`).
    pub fn normalizeIter(input: string): CompositionIter {
        return CompositionIter.fromStr(input, _.decomposing_normalizer.decompositions.compat_mode);
    }

    /// Normalizes UTF-8 `text` into `out` (`normalize_to`).
    pub fn normalizeTo(text: string, out: []u8): usize {
        return composingNormalizeToStr(text, _.decomposing_normalizer.decompositions.compat_mode, out);
    }

    /// Normalizes potentially-ill-formed UTF-8 `text` into `out` (`normalize_utf8_to`).
    pub fn normalizeUtf8To(text: []const u8, out: []u8): usize {
        return composingNormalizeToUtf8(text, _.decomposing_normalizer.decompositions.compat_mode, out);
    }

    /// Normalizes potentially-ill-formed UTF-16 `text` into `out` (`normalize_utf16_to`).
    pub fn normalizeUtf16To(text: []const u16, out: []u16): usize {
        return composingNormalizeToUtf16(text, _.decomposing_normalizer.decompositions.compat_mode, out);
    }

    /// Ported from `macro_rules! normalizer_methods!`: returns byte index up to which `text` is normalized.
    pub fn isNormalizedUpTo(text: string): usize {
        return normalizedPrefixLenStr(text, _.decomposing_normalizer.decompositions.compat_mode, true);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits `text` into normalized prefix + suffix.
    pub fn splitNormalized(text: string): SplitNormalizedResult {
        const up_to = _.isNormalizedUpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: returns `true` if `text` is already normalized.
    pub fn isNormalized(text: string): bool {
        if (isAscii(text)) { return true; }
        let buf: [1024]u8 = undefined;
        const n = _.normalizeTo(text, buf[0..1024]);
        return bytesEq(text, buf[0..n]);
    }

    /// Ported from `macro_rules! normalizer_methods!`: UTF-8 normalized prefix index.
    pub fn isNormalizedUtf8UpTo(text: []const u8): usize {
        return normalizedPrefixLenUtf8(text, _.decomposing_normalizer.decompositions.compat_mode, true);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits potentially-ill-formed UTF-8.
    pub fn splitNormalizedUtf8(text: []const u8): SplitNormalizedResult {
        const up_to = _.isNormalizedUtf8UpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: checks if UTF-8 slice is normalized.
    pub fn isNormalizedUtf8(text: []const u8): bool {
        let buf: [1024]u8 = undefined;
        const n = _.normalizeUtf8To(text, buf[0..1024]);
        if (n != text.len) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (text[i] != buf[i]) { return false; }
            i = i + 1;
        }
        return true;
    }

    /// Ported from `macro_rules! normalizer_methods!`: UTF-16 normalized prefix index.
    pub fn isNormalizedUtf16UpTo(text: []const u16): usize {
        return normalizedPrefixLenUtf16(text, _.decomposing_normalizer.decompositions.compat_mode, true);
    }

    /// Ported from `macro_rules! normalizer_methods!`: splits potentially-ill-formed UTF-16.
    pub fn splitNormalizedUtf16(text: []const u16): SplitNormalizedResult {
        const up_to = _.isNormalizedUtf16UpTo(text);
        return SplitNormalizedResult { prefix_len: up_to, total_len: text.len };
    }

    /// Ported from `macro_rules! normalizer_methods!`: checks if UTF-16 slice is normalized.
    pub fn isNormalizedUtf16(text: []const u16): bool {
        let buf: [1024]u16 = undefined;
        const n = _.normalizeUtf16To(text, buf[0..1024]);
        if (n != text.len) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (text[i] != buf[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}

/// Owned normalizer for performing composing normalization (NFC / NFKC).
/// Mirrors `icu_normalizer::ComposingNormalizer` (`lib.rs:2858`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct ComposingNormalizer {
    pub decomposing_normalizer: DecomposingNormalizer,
    pub canonical_compositions: CanonicalCompositions,

    /// Construct an owned NFC normalizer from compiled data.
    pub static fn newNfc(): ComposingNormalizer {
        return ComposingNormalizerBorrowed.newNfc().staticToOwned();
    }

    /// Construct an owned NFKC normalizer from compiled data.
    pub static fn newNfkc(): ComposingNormalizer {
        return ComposingNormalizerBorrowed.newNfkc().staticToOwned();
    }

    /// Construct an NFC normalizer from a `Baked` provider (`try_new_nfc_unstable`).
    pub static fn tryNewNfcUnstable(provider: Baked): ComposingNormalizer {
        * = provider;
        return ComposingNormalizer.newNfc();
    }

    /// Construct an NFKC normalizer from a `Baked` provider (`try_new_nfkc_unstable`).
    pub static fn tryNewNfkcUnstable(provider: Baked): ComposingNormalizer {
        * = provider;
        return ComposingNormalizer.newNfkc();
    }

    /// Constructs a borrowed view for efficient querying (`as_borrowed`).
    pub fn asBorrowed(): ComposingNormalizerBorrowed {
        return ComposingNormalizerBorrowed {
            decomposing_normalizer: _.decomposing_normalizer.asBorrowed(),
            canonical_compositions: _.canonical_compositions,
        };
    }

    /// Normalizes UTF-8 `text` into output buffer `out`, returning bytes written.
    pub fn normalizeTo(text: string, out: []u8): usize {
        return _.asBorrowed().normalizeTo(text, out);
    }

    /// Returns `true` if `text` is already normalized under this form.
    pub fn isNormalized(text: string): bool {
        return _.asBorrowed().isNormalized(text);
    }

    /// Splits `text` into its maximal already-normalized prefix and remaining suffix.
    pub fn splitNormalized(text: string): SplitNormalizedResult {
        return _.asBorrowed().splitNormalized(text);
    }
}

// ============================================================================
// Top-Level Zero-Allocation Convenience APIs (100% Backward Compatible)
// ============================================================================

/// Normalizes UTF-8 `input` to UAX #15 NFD (Canonical Decomposition) into `out`.
pub fn normalizeNfd(input: string, out: []u8): usize {
    return normalizeStrCore(input, false, false, out);
}

/// Normalizes UTF-8 `input` to UAX #15 NFC (Canonical Decomposition + Composition) into `out`.
pub fn normalizeNfc(input: string, out: []u8): usize {
    return normalizeStrCore(input, false, true, out);
}

/// Normalizes UTF-8 `input` to UAX #15 NFKD (Compatibility Decomposition) into `out`.
pub fn normalizeNfkd(input: string, out: []u8): usize {
    return normalizeStrCore(input, true, false, out);
}

/// Normalizes UTF-8 `input` to UAX #15 NFKC (Compatibility Decomposition + Composition) into `out`.
pub fn normalizeNfkc(input: string, out: []u8): usize {
    return normalizeStrCore(input, true, true, out);
}

/// Returns `true` if UTF-8 `input` is already in Unicode NFC form.
pub fn isNfc(input: string): bool {
    if (isAscii(input)) { return true; }
    let buf: [1024]u8 = undefined;
    const n = normalizeNfc(input, buf[0..1024]);
    return bytesEq(input, buf[0..n]);
}

/// Returns `true` if UTF-8 `input` is already in Unicode NFD form.
pub fn isNfd(input: string): bool {
    if (isAscii(input)) { return true; }
    let buf: [1024]u8 = undefined;
    const n = normalizeNfd(input, buf[0..1024]);
    return bytesEq(input, buf[0..n]);
}

/// Returns `true` if UTF-8 `input` is already in Unicode NFKC form.
pub fn isNfkc(input: string): bool {
    if (isAscii(input)) { return true; }
    let buf: [1024]u8 = undefined;
    const n = normalizeNfkc(input, buf[0..1024]);
    return bytesEq(input, buf[0..n]);
}

/// Returns `true` if UTF-8 `input` is already in Unicode NFKD form.
pub fn isNfkd(input: string): bool {
    if (isAscii(input)) { return true; }
    let buf: [1024]u8 = undefined;
    const n = normalizeNfkd(input, buf[0..1024]);
    return bytesEq(input, buf[0..n]);
}

/// Returns `true` if `a` and `b` are canonically equivalent under Unicode NFC.
pub fn eqNfc(a: string, b: string): bool {
    if (isAscii(a) && isAscii(b)) {
        return bytesEq(a, b);
    }
    let buf_a: [1024]u8 = undefined;
    let buf_b: [1024]u8 = undefined;
    const na = normalizeNfc(a, buf_a[0..1024]);
    const nb = normalizeNfc(b, buf_b[0..1024]);
    return bytesEq(buf_a[0..na], buf_b[0..nb]);
}

/// Returns `true` if `a` and `b` are compatibility equivalent under Unicode NFKC.
pub fn eqNfkc(a: string, b: string): bool {
    if (isAscii(a) && isAscii(b)) {
        return bytesEq(a, b);
    }
    let buf_a: [1024]u8 = undefined;
    let buf_b: [1024]u8 = undefined;
    const na = normalizeNfkc(a, buf_a[0..1024]);
    const nb = normalizeNfkc(b, buf_b[0..1024]);
    return bytesEq(buf_a[0..na], buf_b[0..nb]);
}
