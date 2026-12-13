// @cap/icu-segmenter — Low-level C-ABI declarations for Rust-compiled libcp_icu_segmenter.so
// License: Unicode-3.0 (Upstream: unicode-org/icu4x)

pub @c {
    fn cp_icu_segmenter_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_icu_segmenter_grapheme_breaks(
        text_ptr: [*]const u8!,
        text_len: usize,
        out_ptr: *([*]usize)?,
        out_len: *usize
    ): i32;

    fn cp_icu_segmenter_word_breaks(
        text_ptr: [*]const u8!,
        text_len: usize,
        out_ptr: *([*]usize)?,
        out_len: *usize
    ): i32;

    fn cp_icu_segmenter_sentence_breaks(
        text_ptr: [*]const u8!,
        text_len: usize,
        out_ptr: *([*]usize)?,
        out_len: *usize
    ): i32;

    fn cp_icu_segmenter_line_breaks(
        text_ptr: [*]const u8!,
        text_len: usize,
        out_ptr: *([*]usize)?,
        out_len: *usize
    ): i32;

    fn cp_icu_segmenter_free_offsets(ptr: ([*]usize)?, len: usize);
}
