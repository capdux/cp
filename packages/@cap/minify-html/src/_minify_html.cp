// @cap/minify-html — Low-level C-ABI declarations for Rust-compiled libcp_minify_html.so
// License: MIT (Upstream: wilsonzlin/minify-html)

pub @c {
    fn cp_mhtml_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_mhtml_minify(
        code_ptr: [*]const u8!,
        code_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_mhtml_free(ptr: ([*]u8)?, len: usize);
}
