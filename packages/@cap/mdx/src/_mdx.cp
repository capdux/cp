// @cap/mdx — Low-level C-ABI declarations for Rust-compiled libcp_mdx.so
// License: MIT (Upstream: wooorm/mdxjs-rs)

pub @c {
    fn cp_mdx_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_mdx_compile(
        code_ptr: [*]const u8!,
        code_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_js_ptr: *([*]u8)?,
        out_js_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_mdx_free(ptr: ([*]u8)?, len: usize);
}
