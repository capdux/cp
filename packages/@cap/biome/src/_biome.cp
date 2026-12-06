// @cap/biome — Low-level C-ABI declarations for Rust-compiled libcp_biome.so
// License: MIT (Upstream: biomejs/biome)

pub @c {
    fn cp_biome_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_biome_format_js(
        code_ptr: [*]const u8!,
        code_len: usize,
        filename_ptr: [*]const u8!,
        filename_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_biome_format_json(
        code_ptr: [*]const u8!,
        code_len: usize,
        out_code_ptr: *([*]u8)?,
        out_code_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_biome_free(ptr: ([*]u8)?, len: usize);
}
