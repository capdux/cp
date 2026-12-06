// @cap/oxlint — Low-level C-ABI declarations for Rust-compiled libcp_oxlint.so
// License: MIT (Upstream: oxc-project/oxc)

pub @c {
    fn cp_oxlint_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_oxlint_lint(
        code_ptr: [*]const u8!,
        code_len: usize,
        filename_ptr: [*]const u8!,
        filename_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_json_ptr: *([*]u8)?,
        out_json_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_oxlint_free(ptr: ([*]u8)?, len: usize);
}
