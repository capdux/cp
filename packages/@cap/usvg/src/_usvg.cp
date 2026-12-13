// @cap/usvg — Low-level C-ABI declarations for Rust-compiled libcp_usvg.so
// License: Apache-2.0 OR MIT (Upstream: linebender/resvg)

pub @c {
    fn cp_usvg_version(out_ptr: *([*]const u8)?, out_len: *usize);

    fn cp_usvg_simplify(
        svg_ptr: [*]const u8!,
        svg_len: usize,
        out_svg_ptr: *([*]u8)?,
        out_svg_len: *usize,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_usvg_size(
        svg_ptr: [*]const u8!,
        svg_len: usize,
        out_w: *f32,
        out_h: *f32,
        out_err_ptr: *([*]u8)?,
        out_err_len: *usize
    ): i32;

    fn cp_usvg_free(ptr: ([*]u8)?, len: usize);
}
