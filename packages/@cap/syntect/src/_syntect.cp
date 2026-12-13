// @cap/syntect — Low-level C-ABI declarations for Rust-compiled libcp_syntect.so
// License: MIT (Upstream: trishume/syntect)

pub @c {
    fn cp_syntect_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_syntect_highlight_html(
        code_ptr: [*]const u8!,
        code_len: usize,
        ext_ptr: [*]const u8!,
        ext_len: usize,
        theme_ptr: [*]const u8!,
        theme_len: usize,
        out_html_ptr: *([*]u8)?,
        out_html_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_syntect_list_themes(
        out_ptr: *([*]u8)?,
        out_len: *usize
    ): i32;

    fn cp_syntect_free(ptr: ([*]u8)?, len: usize);
}
