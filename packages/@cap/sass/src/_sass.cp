// @cap/sass — Low-level C-ABI declarations for Rust-compiled libcp_sass.so
// License: MIT (Upstream: undercoat / Dart Sass 1.93.2)

pub @c {
    fn cp_sass_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_sass_compile(
        code_ptr: [*]const u8!,
        code_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_css_ptr: *([*]u8)?,
        out_css_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sass_compile_file(
        path_ptr: [*]const u8!,
        path_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_css_ptr: *([*]u8)?,
        out_css_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_sass_free(ptr: ([*]u8)?, len: usize);
}
