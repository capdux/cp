// @cap/oxipng — Low-level C-ABI declarations for Rust-compiled libcp_oxipng.so
// License: MIT (Upstream: oxipng/oxipng)

pub @c {
    fn cp_oxipng_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_oxipng_optimize(
        png_ptr: [*]const u8!,
        png_len: usize,
        level: u8,
        out_ptr: *([*]u8)?,
        out_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_oxipng_free(ptr: ([*]u8)?, len: usize);
}
