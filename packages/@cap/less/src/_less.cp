// @cap/less — Low-level C-ABI declarations for Rust-compiled libcp_less.so
// License: MIT (Upstream: undercoat / Less 4.1.3)

pub @c {
    fn cp_less_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_less_compile(
        code_ptr: [*]const u8!,
        code_len: usize,
        filename_ptr: [*]const u8!,
        filename_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_css_ptr: *([*]u8)?,
        out_css_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_less_free(ptr: ([*]u8)?, len: usize);
}
