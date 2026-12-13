// @cap/rustybuzz — Low-level C-ABI declarations for Rust-compiled libcp_rustybuzz.so
// License: MIT (Upstream: harfbuzz/rustybuzz)

pub @c {
    fn cp_rustybuzz_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_rustybuzz_shape(
        font_ptr: [*]const u8!,
        font_len: usize,
        face_index: u32,
        text_ptr: [*]const u8!,
        text_len: usize,
        out_tsv_ptr: *([*]u8)?,
        out_tsv_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_rustybuzz_measure(
        font_ptr: [*]const u8!,
        font_len: usize,
        face_index: u32,
        text_ptr: [*]const u8!,
        text_len: usize,
        out_glyph_count: *usize,
        out_total_x_advance: *i32,
        out_units_per_em: *u16,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_rustybuzz_free(ptr: ([*]u8)?, len: usize);
}
