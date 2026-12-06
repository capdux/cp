// @cap/lightningcss — Low-level C-ABI declarations for Rust-compiled libcp_lightningcss.so
// License: MPL-2.0 (Upstream: parcel-bundler/lightningcss)

pub @c {
    fn cp_lcss_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_lcss_transform(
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

    fn cp_lcss_bundle(
        entry_ptr: [*]const u8!,
        entry_len: usize,
        opts_json_ptr: [*]const u8!,
        opts_json_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_map_ptr: *([*]u8)?,
        out_map_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_lcss_free(ptr: ([*]u8)?, len: usize);
}
