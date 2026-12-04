// Source: crates.io/unicode-segmentation (https://github.com/unicode-rs/unicode-segmentation)
// UAX #29 Sentence Boundary Segmentation (SentenceBreaks, USentenceBounds, USentenceBoundIndices,
// UnicodeSentences, UnicodeSentenceIndices).
// 1:1 port of Rust `unicode-segmentation/src/sentence.rs` (Unicode 18.0.0).

import {
    decode_utf8_at,
    has_alphanumeric_str,
} from "./tables_grapheme.cp";
import {
    SentenceCat,
    sentence_category,
} from "./tables_sentence.cp";
import {
    SizeHint,
    IndexedStr,
} from "./grapheme.cp";

fn sentence_min_usize(a: usize, b: usize): usize {
    return if (a < b) a else b;
}

fn sentence_saturating_sub(a: usize, b: usize): usize {
    if (a < b) {
        return 0;
    }
    return a - b;
}

// ---------------------------------------------------------------------------
// Forward Sentence Break State Machine (`sentence::fwd`)
// ---------------------------------------------------------------------------

/// Describe a parsed part of source string as described in:
/// https://unicode.org/reports/tr29/#Default_Sentence_Boundaries
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum StatePart: u8 {
    Sot = 0,
    Eot = 1,
    Other = 2,
    CR = 3,
    LF = 4,
    Sep = 5,
    ATerm = 6,
    UpperLower = 7,
    ClosePlus = 8,
    SpPlus = 9,
    STerm = 10,
}

/// 4-element sliding window state for UAX #29 sentence boundary rules.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct SentenceBreaksState {
    p0: StatePart,
    p1: StatePart,
    p2: StatePart,
    p3: StatePart,

    static fn initial(): SentenceBreaksState {
        return SentenceBreaksState{
            p0: .Sot,
            p1: .Sot,
            p2: .Sot,
            p3: .Sot,
        };
    }

    fn get(idx: usize): StatePart {
        if (idx == 0) { return _.p0; }
        if (idx == 1) { return _.p1; }
        if (idx == 2) { return _.p2; }
        return _.p3;
    }

    /// Attempt to advance the internal state by one part.
    /// Adjacent `SC_Close` and `SC_Sp` runs are collapsed into `ClosePlus` / `SpPlus`.
    fn advance(cat: SentenceCat): SentenceBreaksState {
        if (_.p3 == .ClosePlus && cat == .SC_Close) {
            return _;
        }
        if (_.p3 == .SpPlus && cat == .SC_Sp) {
            return _;
        }
        let next_part: StatePart = .Other;
        if (cat == .SC_CR) {
            next_part = .CR;
        } else if (cat == .SC_LF) {
            next_part = .LF;
        } else if (cat == .SC_Sep) {
            next_part = .Sep;
        } else if (cat == .SC_ATerm) {
            next_part = .ATerm;
        } else if (cat == .SC_Upper || cat == .SC_Lower) {
            next_part = .UpperLower;
        } else if (cat == .SC_Close) {
            next_part = .ClosePlus;
        } else if (cat == .SC_Sp) {
            next_part = .SpPlus;
        } else if (cat == .SC_STerm) {
            next_part = .STerm;
        }
        return SentenceBreaksState{
            p0: _.p1,
            p1: _.p2,
            p2: _.p3,
            p3: next_part,
        };
    }

    /// Transition state to end-of-text (`Eot`).
    fn end(): SentenceBreaksState {
        return SentenceBreaksState{
            p0: _.p1,
            p1: _.p2,
            p2: _.p3,
            p3: .Eot,
        };
    }

    /// Check if state head matches a single `StatePart`.
    fn match1(part: StatePart): bool {
        return part == _.p3;
    }

    /// Check if the last two `StatePart`s in state match `(part1, part2)`.
    fn match2(part1: StatePart, part2: StatePart): bool {
        return part1 == _.p2 && part2 == _.p3;
    }
}

/// Rule SB8: https://unicode.org/reports/tr29/#SB8
/// `ATerm Close* Sp* × ( ¬(OLetter | Upper | Lower | ParaSep | SATerm) )* Lower`
fn match_sb8(state: SentenceBreaksState, ahead: string): bool {
    let idx: usize = if (state.p3 == .SpPlus) 2 else 3;
    if (state.get(idx) == .ClosePlus) {
        idx -= 1;
    }

    if (state.get(idx) == .ATerm) {
        let pos: usize = 0;
        while (pos < ahead.len) {
            const r = decode_utf8_at(ahead, pos);
            if (r.len == 0) { break; }
            pos += r.len;
            const cat = sentence_category(r.cp).cat;
            if (cat == .SC_Lower) {
                return true;
            }
            if (cat == .SC_OLetter
                || cat == .SC_Upper
                || cat == .SC_Sep
                || cat == .SC_CR
                || cat == .SC_LF
                || cat == .SC_STerm
                || cat == .SC_ATerm)
            {
                return false;
            }
        }
    }

    return false;
}

/// Rule SB8a: https://unicode.org/reports/tr29/#SB8a
/// `SATerm Close* Sp* × ( SContinue | SATerm )`
fn match_sb8a(state: SentenceBreaksState): bool {
    let idx: usize = if (state.p3 == .SpPlus) 2 else 3;
    if (state.get(idx) == .ClosePlus) {
        idx -= 1;
    }
    const p = state.get(idx);
    return p == .STerm || p == .ATerm;
}

/// Rule SB9: https://unicode.org/reports/tr29/#SB9
/// `SATerm Close* × ( Close | Sp | ParaSep )`
fn match_sb9(state: SentenceBreaksState): bool {
    const idx: usize = if (state.p3 == .ClosePlus) 2 else 3;
    const p = state.get(idx);
    return p == .STerm || p == .ATerm;
}

/// Rule SB11: https://unicode.org/reports/tr29/#SB11
/// `SATerm Close* Sp* ParaSep? ÷`
fn match_sb11(state: SentenceBreaksState): bool {
    let idx: usize = 3;
    if (state.p3 == .Sep || state.p3 == .CR || state.p3 == .LF) {
        idx = 2;
    }
    if (state.get(idx) == .SpPlus) {
        idx -= 1;
    }
    if (state.get(idx) == .ClosePlus) {
        idx -= 1;
    }
    const p = state.get(idx);
    return p == .STerm || p == .ATerm;
}

/// Low-level iterator yielding byte offsets of UAX #29 sentence break positions.
@[Copy, Clone, Debug]
pub struct SentenceBreaks {
    /// Underlying source string.
    pub string: string,
    pos: usize,
    state: SentenceBreaksState,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        const slen = _.string.len;
        return SizeHint{ lower: sentence_min_usize(slen, 2), upper: slen + 1 };
    }

    /// Yield the byte offset of the next sentence boundary, or `null` when exhausted.
    pub fn next(*_): usize? {
        while (_.pos < _.string.len) {
            const position_before = _.pos;
            const state_before = _.state;
            const r = decode_utf8_at(_.string, _.pos);
            if (r.len == 0) { break; }

            const next_cat = sentence_category(r.cp).cat;
            _.pos += r.len;
            _.state = _.state.advance(next_cat);

            // SB1: sot ÷ Any
            if (state_before.match1(.Sot)) {
                return position_before;
            }

            // SB3: CR × LF
            if (next_cat == .SC_LF && state_before.match1(.CR)) {
                continue;
            }

            // SB4: ParaSep ÷
            if (state_before.match1(.Sep) || state_before.match1(.CR) || state_before.match1(.LF)) {
                return position_before;
            }

            // SB5: X (Extend | Format)* -> X
            if (next_cat == .SC_Extend || next_cat == .SC_Format) {
                _.state = state_before;
                continue;
            }

            // SB6: ATerm × Numeric
            if (next_cat == .SC_Numeric && state_before.match1(.ATerm)) {
                continue;
            }

            // SB7: (Upper | Lower) ATerm × Upper
            if (next_cat == .SC_Upper && state_before.match2(.UpperLower, .ATerm)) {
                continue;
            }

            // SB8: ATerm Close* Sp* × ( ¬(OLetter | Upper | Lower | ParaSep | SATerm) )* Lower
            if (match_sb8(state_before, _.string[position_before.._.string.len])) {
                continue;
            }

            // SB8a: SATerm Close* Sp* × ( SContinue | SATerm )
            if ((next_cat == .SC_SContinue || next_cat == .SC_STerm || next_cat == .SC_ATerm)
                && match_sb8a(state_before))
            {
                continue;
            }

            // SB9: SATerm Close* × ( Close | Sp | ParaSep )
            if ((next_cat == .SC_Close
                || next_cat == .SC_Sp
                || next_cat == .SC_Sep
                || next_cat == .SC_CR
                || next_cat == .SC_LF)
                && match_sb9(state_before))
            {
                continue;
            }

            // SB10: SATerm Close* Sp* × ( Sp | ParaSep )
            if ((next_cat == .SC_Sp
                || next_cat == .SC_Sep
                || next_cat == .SC_CR
                || next_cat == .SC_LF)
                && match_sb8a(state_before))
            {
                continue;
            }

            // SB11: SATerm Close* Sp* ParaSep? ÷
            if (match_sb11(state_before)) {
                return position_before;
            }

            // SB998: Any × Any
        }

        // SB2: Any ÷ eot
        if (_.state.match1(.Sot) || _.state.match1(.Eot)) {
            return null;
        }
        _.state = _.state.end();
        return _.pos;
    }
}

/// Create a new [`SentenceBreaks`] iterator over `source`.
pub fn new_sentence_breaks(source: string): SentenceBreaks {
    return SentenceBreaks{
        string: source,
        pos: 0,
        state: SentenceBreaksState.initial(),
    };
}

// ---------------------------------------------------------------------------
// Public Sentence Iterators
// ---------------------------------------------------------------------------

/// External iterator for a string's
/// [sentence boundaries](http://www.unicode.org/reports/tr29/#Sentence_Boundaries).
///
/// This struct is created by the `split_sentence_bounds` method on the [`UnicodeSegmentation`]
/// trait. See its documentation for more.
@[Copy, Clone, Debug]
pub struct USentenceBounds {
    iter: SentenceBreaks,
    sentence_start: usize?,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        const inner_hint = _.iter.size_hint();
        let upper_adj: usize? = null;
        if (u := inner_hint.upper) {
            upper_adj = sentence_saturating_sub(u, 1);
        }
        return SizeHint{
            lower: sentence_saturating_sub(inner_hint.lower, 1),
            upper: upper_adj,
        };
    }

    /// Advance forward and yield the next sentence-boundary slice, or `null`.
    pub fn next(*_): string? {
        if (_.sentence_start == null) {
            if (start_pos := _.iter.next()) {
                _.sentence_start = start_pos;
            } else {
                return null;
            }
        }
        if (break_pos := _.iter.next()) {
            const start_pos = _.sentence_start ?? 0;
            const sentence = _.iter.string[start_pos..break_pos];
            _.sentence_start = break_pos;
            return sentence;
        }
        return null;
    }
}

/// External iterator for sentence boundaries and byte offsets.
///
/// This struct is created by the `split_sentence_bound_indices` method on the
/// [`UnicodeSegmentation`] trait. See its documentation for more.
@[Copy, Clone, Debug]
pub struct USentenceBoundIndices {
    iter: USentenceBounds,
    next_offset: usize,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        return _.iter.size_hint();
    }

    /// Advance forward and yield the next `(byte_offset, sentence_slice)`, or `null`.
    pub fn next(*_): IndexedStr? {
        const pos = _.next_offset;
        if (s := _.iter.next()) {
            _.next_offset += s.len;
            return IndexedStr{ offset: pos, slice: s };
        }
        return null;
    }
}

/// An iterator over the substrings of a string which, after splitting the string on
/// [sentence boundaries](http://www.unicode.org/reports/tr29/#Sentence_Boundaries),
/// contain any characters with the
/// [Alphabetic](http://unicode.org/reports/tr44/#Alphabetic)
/// property, or with
/// [General_Category=Number](http://unicode.org/reports/tr44/#General_Category_Values).
///
/// This struct is created by the `unicode_sentences` method on the [`UnicodeSegmentation`] trait.
@[Copy, Clone, Debug]
pub struct UnicodeSentences {
    inner: USentenceBounds,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        return SizeHint{ lower: 0, upper: _.inner.size_hint().upper };
    }

    /// Advance forward and yield the next alphanumeric sentence slice, or `null`.
    pub fn next(*_): string? {
        while (s := _.inner.next()) {
            if (has_alphanumeric_str(s)) {
                return s;
            }
        }
        return null;
    }
}

/// An iterator over alphanumeric sentences and their byte offsets.
@[Copy, Clone, Debug]
pub struct UnicodeSentenceIndices {
    inner: USentenceBoundIndices,

    /// Returns the bounds on the remaining length of the iterator.
    pub fn size_hint(): SizeHint {
        return SizeHint{ lower: 0, upper: _.inner.size_hint().upper };
    }

    /// Advance forward and yield the next `(byte_offset, sentence_slice)`, or `null`.
    pub fn next(*_): IndexedStr? {
        while (item := _.inner.next()) {
            if (has_alphanumeric_str(item.slice)) {
                return item;
            }
        }
        return null;
    }
}

/// Create a new [`USentenceBounds`] iterator over `source`.
pub fn new_sentence_bounds(source: string): USentenceBounds {
    return USentenceBounds{
        iter: new_sentence_breaks(source),
        sentence_start: null,
    };
}

/// Create a new [`USentenceBoundIndices`] iterator over `source`.
pub fn new_sentence_bound_indices(source: string): USentenceBoundIndices {
    return USentenceBoundIndices{
        iter: new_sentence_bounds(source),
        next_offset: 0,
    };
}

/// Create a new [`UnicodeSentences`] iterator over `s`.
pub fn new_unicode_sentences(s: string): UnicodeSentences {
    return UnicodeSentences{
        inner: new_sentence_bounds(s),
    };
}

/// Create a new [`UnicodeSentenceIndices`] iterator over `s`.
pub fn new_unicode_sentence_indices(s: string): UnicodeSentenceIndices {
    return UnicodeSentenceIndices{
        inner: new_sentence_bound_indices(s),
    };
}
