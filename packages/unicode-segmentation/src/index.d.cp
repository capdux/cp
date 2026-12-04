// Type definitions for CP

import { Graphemes, GraphemeIndices, new_graphemes, new_grapheme_indices } from "./grapheme.cp";
import { UnicodeWords, UnicodeWordIndices, UWordBounds, UWordBoundIndices, new_unicode_words, new_unicode_word_indices, new_word_bounds, new_word_bound_indices } from "./word.cp";
import { UnicodeSentences, UnicodeSentenceIndices, USentenceBounds, USentenceBoundIndices, new_unicode_sentences, new_unicode_sentence_indices, new_sentence_bounds, new_sentence_bound_indices } from "./sentence.cp";
export trait UnicodeSegmentation {
    fn graphemes(is_extended: bool): Graphemes;
    fn grapheme_indices(is_extended: bool): GraphemeIndices;
    fn unicode_words(): UnicodeWords;
    fn unicode_word_indices(): UnicodeWordIndices;
    fn split_word_bounds(): UWordBounds;
    fn split_word_bound_indices(): UWordBoundIndices;
    fn unicode_sentences(): UnicodeSentences;
    fn split_sentence_bounds(): USentenceBounds;
    fn split_sentence_bound_indices(): USentenceBoundIndices;
}

export class StrSegmenter {
    text: string,
    fn new(s: string): StrSegmenter;
    fn unicode_sentence_indices(): UnicodeSentenceIndices;
}

export fn segment(s: string): StrSegmenter;
export fn is_no_std_mode(): bool;
export class GraphemeSpan {
    start: usize,
    end: usize,
    fn byteLen(): usize;
}

export class GraphemeIter {
    src: string,
    inner: GraphemeIndices,
    fn new(src: string): GraphemeIter;
    fn next(_: auto): GraphemeSpan?;
    fn reset(_: auto);
}

export fn countGraphemes(src: string): usize;
export fn nthGrapheme(src: string, idx: usize): GraphemeSpan?;
export fn sliceGraphemes(src: string, start_idx: usize, max_count: usize): GraphemeSpan;
export class WordIter {
    src: string,
    bounds_iter: UWordBoundIndices,
    words_iter: UnicodeWordIndices,
    fn new(src: string): WordIter;
    fn reset(_: auto);
    fn next(_: auto): GraphemeSpan?;
    fn nextUnicodeWord(_: auto): GraphemeSpan?;
}

export fn countUnicodeWords(src: string): usize;
