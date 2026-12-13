// Type definitions for CP

import { cp_icu_segmenter_version, cp_icu_segmenter_grapheme_breaks, cp_icu_segmenter_word_breaks, cp_icu_segmenter_sentence_breaks, cp_icu_segmenter_line_breaks, cp_icu_segmenter_free_offsets } from "./_icu_segmenter.cp";
export error IcuSegmenterError { InvalidUtf8, OutOfMemory }

export fn version(): &[]u8;
export fn graphemeBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;
export fn wordBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;
export fn sentenceBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;
export fn lineBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;
