// Type definitions for CP

import { GraphemeCat, Graphemes, grapheme_category, decode_utf8_at, new_graphemes, new_unicode_words, new_word_bounds, new_unicode_sentences, new_sentence_bounds, countGraphemes } from "unicode-segmentation";
export enum GraphemeClass {
    Other = 0,
    Prepend = 1,
    CR = 2,
    LF = 3,
    Control = 4,
    Extend = 5,
    Regional_Indicator = 6,
    SpacingMark = 7,
    L = 8,
    V = 9,
    T = 10,
    LV = 11,
    LVT = 12,
    ZWJ = 13,
    Extended_Pictographic = 14,
    RI = 15
}

export fn toCodePoints(alloc: std.mem.Allocator, str: &[]u8): []u32 ! AnyErr;
export fn fromCodePoint(alloc: std.mem.Allocator, code_points: &[]u32): []u8 ! AnyErr;
export fn codePointToClass(code_point: u32): GraphemeClass;
export fn graphemeBreakAtIndex(code_points: &[]u32, index: usize): &[]u8;
export class GraphemeBreaker {
    src: &[]u8,
    inner: Graphemes,
    fn init(str: &[]u8): GraphemeBreaker;
    fn next(_: auto): (&[]u8)?;
    fn reset(_: auto);
}

export fn splitGraphemes(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;
export fn graphemeCount(str: &[]u8): usize;
export fn splitWords(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;
export fn splitWordBounds(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;
export fn splitSentences(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;
export fn splitSentenceBounds(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;
