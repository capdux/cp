// @cap/rspack — Low-level C-ABI declarations for Rust-compiled libcp_rspack.so
// License: MIT (Upstream: web-infra-dev/rspack)

pub @c {
    fn cp_rspack_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_rspack_build(
        config_json_ptr: [*]const u8!,
        config_json_len: usize,
        out_json_ptr: *([*]u8)?,
        out_json_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_rspack_free(ptr: ([*]u8)?, len: usize);
}
