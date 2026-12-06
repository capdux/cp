// @cap/oxfmt — Low-level C-ABI declarations for Rust-compiled libcp_oxfmt.so
// License: MIT (Upstream: oxc-project/oxc oxc_formatter)

pub @c {
    fn cp_oxfmt_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_oxfmt_format(
        code_ptr: [*]const u8!,
        code_len: usize,
        filename_ptr: [*]const u8!,
        filename_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_oxfmt_free(ptr: ([*]u8)?, len: usize);
}
