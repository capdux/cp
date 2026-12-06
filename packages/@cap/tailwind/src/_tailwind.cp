// @cap/tailwind — Low-level C-ABI declarations for Rust-compiled libcp_tailwind.so
// License: Apache-2.0 (Tailwind CSS v4.3.5 + tailwindcss-oxide)

pub @c {
    fn cp_tw_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_tw_compile(
        css_ptr: [*]const u8!,
        css_len: usize,
        candidates_ptr: [*]const u8!,
        candidates_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_css_ptr: *([*]u8)?,
        out_css_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_tw_scan_and_compile(
        css_ptr: [*]const u8!,
        css_len: usize,
        scan_dir_ptr: [*]const u8!,
        scan_dir_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_css_ptr: *([*]u8)?,
        out_css_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_tw_free(ptr: ([*]u8)?, len: usize);
}
