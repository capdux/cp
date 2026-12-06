// @cap/swc — Low-level C-ABI declarations for Rust-compiled libcp_swc.so
// License: Apache-2.0 (Upstream: swc-project/swc)

pub @c {
    fn cp_swc_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_swc_transform(
        code_ptr: [*]const u8!,
        code_len: usize,
        filename_ptr: [*]const u8!,
        filename_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_swc_minify(
        code_ptr: [*]const u8!,
        code_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_swc_free(ptr: ([*]u8)?, len: usize);
}
