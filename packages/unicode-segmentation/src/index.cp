// Source: crates.io/unicode-segmentation (https://github.com/unicode-rs/unicode-segmentation)
// Iterators which split strings on Grapheme Cluster, Word, or Sentence boundaries, according
// to the Unicode Standard Annex #29 (UAX #29, Unicode 18.0.0) rules.
// 1:1 port of Rust `unicode-segmentation/src/lib.rs` with thin legacy compatibility wrappers.

export * from "./tables_grapheme.cp";
export * from "./tables_word.cp";
export * from "./tables_sentence.cp";
export * from "./grapheme.cp";
export * from "./word.cp";
export * from "./sentence.cp";

import {
    Graphemes,
    GraphemeIndices,
    new_graphemes,
    new_grapheme_indices,
} from "./grapheme.cp";
import {
    UnicodeWords,
    UnicodeWordIndices,
    UWordBounds,
    UWordBoundIndices,
    new_unicode_words,
    new_unicode_word_indices,
    new_word_bounds,
    new_word_bound_indices,
} from "./word.cp";
import {
    UnicodeSentences,
    UnicodeSentenceIndices,
    USentenceBounds,
    USentenceBoundIndices,
    new_unicode_sentences,
    new_unicode_sentence_indices,
    new_sentence_bounds,
    new_sentence_bound_indices,
} from "./sentence.cp";

/// Compile-time feature flag indicating `#![no_std]` zero-allocation mode.
pub const FEATURE_NO_STD: bool = true;

// ---------------------------------------------------------------------------
// Official Rust `UnicodeSegmentation` Trait & Implementation
// ---------------------------------------------------------------------------

/// Methods for segmenting strings according to
/// [Unicode Standard Annex #29](http://www.unicode.org/reports/tr29/).
pub trait UnicodeSegmentation {
    /// Returns an iterator over the [grapheme clusters](http://www.unicode.org/reports/tr29/#Grapheme_Cluster_Boundaries) of `self`.
    ///
    /// If `is_extended` is true, the iterator is over the *extended grapheme clusters*;
    /// otherwise, the iterator is over the *legacy grapheme clusters*.
    /// UAX #29 recommends extended grapheme cluster boundaries for general processing.
    fn graphemes(is_extended: bool): Graphemes;

    /// Returns an iterator over the grapheme clusters of `self` and their
    /// byte offsets. See `graphemes()` for more information.
    fn grapheme_indices(is_extended: bool): GraphemeIndices;

    /// Returns an iterator over the words of `self`, separated on
    /// [UAX #29 word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries).
    ///
    /// Here, "words" are those substrings which, after splitting on UAX #29 word boundaries,
    /// contain any alphanumeric characters (`Alphabetic` or `General_Category=Number`).
    fn unicode_words(): UnicodeWords;

    /// Returns an iterator over the words of `self`, separated on
    /// [UAX #29 word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries), and their
    /// byte offsets.
    fn unicode_word_indices(): UnicodeWordIndices;

    /// Returns an iterator over substrings of `self` separated on
    /// [UAX #29 word boundaries](http://www.unicode.org/reports/tr29/#Word_Boundaries).
    ///
    /// The concatenation of the substrings returned by this function is the original string.
    fn split_word_bounds(): UWordBounds;

    /// Returns an iterator over substrings of `self`, split on UAX #29 word boundaries,
    /// and their byte offsets. See `split_word_bounds()` for more information.
    fn split_word_bound_indices(): UWordBoundIndices;

    /// Returns an iterator over substrings of `self` separated on
    /// [UAX #29 sentence boundaries](http://www.unicode.org/reports/tr29/#Sentence_Boundaries)
    /// that contain at least one alphanumeric character (`Alphabetic` or `General_Category=Number`).
    fn unicode_sentences(): UnicodeSentences;

    /// Returns an iterator over substrings of `self` separated on
    /// [UAX #29 sentence boundaries](http://www.unicode.org/reports/tr29/#Sentence_Boundaries).
    ///
    /// The concatenation of the substrings returned by this function is the original string.
    fn split_sentence_bounds(): USentenceBounds;

    /// Returns an iterator over substrings of `self`, split on UAX #29 sentence boundaries,
    /// and their byte offsets. See `split_sentence_bounds()` for more information.
    fn split_sentence_bound_indices(): USentenceBoundIndices;
}

/// Zero-copy string view implementing [`UnicodeSegmentation`] (CP equivalent of `impl UnicodeSegmentation for str`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StrSegmenter {
    /// Underlying UTF-8 string slice.
    pub text: string,

    /// Wrap a string slice for UAX #29 segmentation via [`UnicodeSegmentation`].
    pub static fn new(s: string): StrSegmenter {
        return StrSegmenter{ text: s };
    }

    /// Returns an iterator over alphanumeric sentences and their byte offsets.
    pub fn unicode_sentence_indices(): UnicodeSentenceIndices {
        return new_unicode_sentence_indices(_.text);
    }
}

impl UnicodeSegmentation for StrSegmenter {
    fn graphemes(is_extended: bool): Graphemes {
        return new_graphemes(_.text, is_extended);
    }

    fn grapheme_indices(is_extended: bool): GraphemeIndices {
        return new_grapheme_indices(_.text, is_extended);
    }

    fn unicode_words(): UnicodeWords {
        return new_unicode_words(_.text);
    }

    fn unicode_word_indices(): UnicodeWordIndices {
        return new_unicode_word_indices(_.text);
    }

    fn split_word_bounds(): UWordBounds {
        return new_word_bounds(_.text);
    }

    fn split_word_bound_indices(): UWordBoundIndices {
        return new_word_bound_indices(_.text);
    }

    fn unicode_sentences(): UnicodeSentences {
        return new_unicode_sentences(_.text);
    }

    fn split_sentence_bounds(): USentenceBounds {
        return new_sentence_bounds(_.text);
    }

    fn split_sentence_bound_indices(): USentenceBoundIndices {
        return new_sentence_bound_indices(_.text);
    }
}

/// Convenience constructor returning a [`StrSegmenter`] over `s`.
pub fn segment(s: string): StrSegmenter {
    return StrSegmenter.new(s);
}

/// Returns `true` when compiled in `no_std` zero-allocation mode.
@cfg(FEATURE_NO_STD)
pub fn is_no_std_mode(): bool {
    return true;
}

// ---------------------------------------------------------------------------
// Thin Legacy Compatibility Wrappers (delegating 100% to the 1:1 Rust kernel)
// ---------------------------------------------------------------------------

/// Byte-offset span `[start, end)` within the source UTF-8 string.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GraphemeSpan {
    /// Start byte offset (inclusive).
    pub start: usize,
    /// End byte offset (exclusive).
    pub end: usize,

    /// Return the byte length of this span.
    pub fn byteLen(): usize {
        return _.end - _.start;
    }
}

/// Thin wrapper over [`GraphemeIndices`] yielding [`GraphemeSpan`] byte ranges.
@[Copy, Clone, Debug]
pub struct GraphemeIter {
    src: string,
    inner: GraphemeIndices,

    /// Create a new extended grapheme cluster span iterator over `src`.
    pub static fn new(src: string): GraphemeIter {
        return GraphemeIter{ src: src, inner: new_grapheme_indices(src, true) };
    }

    /// Yield the next extended grapheme cluster byte span, or `null`.
    pub fn next(*_): GraphemeSpan? {
        if (item := _.inner.next()) {
            return GraphemeSpan{ start: item.offset, end: item.offset + item.slice.len };
        }
        return null;
    }

    /// Reset iteration back to byte offset `0`.
    pub fn reset(*_) {
        _.inner = new_grapheme_indices(_.src, true);
    }
}

/// Count the total number of extended grapheme clusters in `src`.
pub fn countGraphemes(src: string): usize {
    let it = new_graphemes(src, true);
    let count: usize = 0;
    while (it.next() != null) {
        count += 1;
    }
    return count;
}

/// Return the byte span of the `idx`-th (0-based) extended grapheme cluster, or `null`.
pub fn nthGrapheme(src: string, idx: usize): GraphemeSpan? {
    let it = new_grapheme_indices(src, true);
    let cur: usize = 0;
    while (item := it.next()) {
        if (cur == idx) {
            return GraphemeSpan{ start: item.offset, end: item.offset + item.slice.len };
        }
        cur += 1;
    }
    return null;
}

/// Return the combined byte span covering up to `max_count` extended grapheme clusters
/// starting at grapheme index `start_idx`.
pub fn sliceGraphemes(src: string, start_idx: usize, max_count: usize): GraphemeSpan {
    if (max_count == 0) {
        if (sp := nthGrapheme(src, start_idx)) {
            return GraphemeSpan{ start: sp.start, end: sp.start };
        }
        return GraphemeSpan{ start: src.len, end: src.len };
    }
    let it = new_grapheme_indices(src, true);
    let cur: usize = 0;
    let span_start: usize = src.len;
    let span_end: usize = src.len;
    let started = false;
    while (item := it.next()) {
        if (cur == start_idx) {
            span_start = item.offset;
            span_end = item.offset + item.slice.len;
            started = true;
        } else if (started) {
            span_end = item.offset + item.slice.len;
        }
        cur += 1;
        if (started && cur >= start_idx + max_count) {
            break;
        }
    }
    return GraphemeSpan{ start: span_start, end: span_end };
}

/// Thin wrapper over [`UWordBoundIndices`] / [`UnicodeWordIndices`] yielding [`GraphemeSpan`] ranges.
@[Copy, Clone, Debug]
pub struct WordIter {
    src: string,
    bounds_iter: UWordBoundIndices,
    words_iter: UnicodeWordIndices,

    /// Create a new word boundary span iterator over `src`.
    pub static fn new(src: string): WordIter {
        return WordIter{
            src: src,
            bounds_iter: new_word_bound_indices(src),
            words_iter: new_unicode_word_indices(src),
        };
    }

    /// Reset iteration back to byte offset `0`.
    pub fn reset(*_) {
        _.bounds_iter = new_word_bound_indices(_.src);
        _.words_iter = new_unicode_word_indices(_.src);
    }

    /// Yield the next UAX #29 word-boundary segment span, or `null`.
    pub fn next(*_): GraphemeSpan? {
        if (item := _.bounds_iter.next()) {
            return GraphemeSpan{ start: item.offset, end: item.offset + item.slice.len };
        }
        return null;
    }

    /// Yield the next Unicode word span (alphanumeric segments only), or `null`.
    pub fn nextUnicodeWord(*_): GraphemeSpan? {
        if (item := _.words_iter.next()) {
            return GraphemeSpan{ start: item.offset, end: item.offset + item.slice.len };
        }
        return null;
    }
}

/// Count the total number of Unicode words (alphanumeric word segments) in `src`.
pub fn countUnicodeWords(src: string): usize {
    let it = new_unicode_words(src);
    let count: usize = 0;
    while (it.next() != null) {
        count += 1;
    }
    return count;
}
