// @cap/resvg — Low-level C-ABI declarations for Rust-compiled libcp_resvg.so
// License: MPL-2.0 (Upstream: linebender/resvg)

pub @c {
    fn cp_resvg_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_resvg_render_png(
        svg_ptr: [*]const u8!,
        svg_len: usize,
        target_width: u32,
        target_height: u32,
        out_ptr: *([*]u8)?,
        out_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_resvg_free(ptr: ([*]u8)?, len: usize);
}
