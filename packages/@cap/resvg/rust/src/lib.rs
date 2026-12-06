use std::ptr;
use std::slice;

unsafe fn write_out_bytes(bytes: Vec<u8>, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = bytes.into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    write_out_bytes(s.into_bytes(), out_ptr, out_len);
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = ptr::null_mut();
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
}

#[no_mangle]
pub unsafe extern "C" fn cp_resvg_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_resvg_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "resvg-0.50.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Render an SVG UTF-8 string to PNG bytes using resvg + tiny-skia.
/// If `target_width` or `target_height` is 0, uses the SVG's intrinsic dimension (or scales proportionally).
/// Thread-safe: pure per-call state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_resvg_render_png(
    svg_ptr: *const u8,
    svg_len: usize,
    target_width: u32,
    target_height: u32,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<Vec<u8>, String> {
        if svg_len == 0 || svg_ptr.is_null() {
            return Err("empty or null SVG input".to_string());
        }
        let bytes = slice::from_raw_parts(svg_ptr, svg_len);
        let svg_str = std::str::from_utf8(bytes)
            .map_err(|e| format!("invalid utf-8 in SVG: {}", e))?;

        let opt = resvg::usvg::Options::default();
        let tree = resvg::usvg::Tree::from_str(svg_str, &opt)
            .map_err(|e| format!("svg parse error: {}", e))?;

        let src_size = tree.size();
        let src_w = src_size.width().max(1.0);
        let src_h = src_size.height().max(1.0);

        let (dst_w, dst_h) = match (target_width, target_height) {
            (0, 0) => (src_w.ceil() as u32, src_h.ceil() as u32),
            (w, 0) => {
                let scale = (w as f32) / src_w;
                (w, (src_h * scale).ceil().max(1.0) as u32)
            }
            (0, h) => {
                let scale = (h as f32) / src_h;
                ((src_w * scale).ceil().max(1.0) as u32, h)
            }
            (w, h) => (w, h),
        };

        let mut pixmap = resvg::tiny_skia::Pixmap::new(dst_w, dst_h)
            .ok_or_else(|| format!("failed to allocate pixmap {}x{}", dst_w, dst_h))?;

        let sx = (dst_w as f32) / src_w;
        let sy = (dst_h as f32) / src_h;
        let transform = resvg::tiny_skia::Transform::from_scale(sx, sy);

        resvg::render(&tree, transform, &mut pixmap.as_mut());

        pixmap
            .encode_png()
            .map_err(|e| format!("png encode error: {}", e))
    });

    match result {
        Ok(Ok(png_bytes)) => {
            write_out_bytes(png_bytes, out_ptr, out_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "resvg panic during render".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
