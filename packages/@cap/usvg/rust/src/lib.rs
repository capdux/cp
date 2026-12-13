use std::ptr;
use std::slice;

use usvg::{Options, Resolvers, Tree, WriteOptions};

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = s.into_bytes().into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    *out_ptr = ptr;
    *out_len = len;
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    if !out_ptr.is_null() {
        *out_ptr = ptr::null_mut();
    }
    if !out_len.is_null() {
        *out_len = 0;
    }
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    if len == 0 {
        return Ok("");
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    let bytes = slice::from_raw_parts(ptr, len);
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

#[no_mangle]
pub unsafe extern "C" fn cp_usvg_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_usvg_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "usvg-0.51.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Parse and simplify an SVG document using usvg, returning the simplified SVG XML.
#[no_mangle]
pub unsafe extern "C" fn cp_usvg_simplify(
    svg_ptr: *const u8,
    svg_len: usize,
    out_svg_ptr: *mut *mut u8,
    out_svg_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_svg_ptr, out_svg_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let svg = read_utf8(svg_ptr, svg_len)?;
        let opt = Options::default();
        let resolvers = Resolvers::default();
        let tree = Tree::from_str(svg, &opt, &resolvers)
            .map_err(|e| format!("usvg parse error: {}", e))?;
        Ok(tree.to_string(&WriteOptions::default()))
    });

    match result {
        Ok(Ok(out)) => {
            write_out_string(out, out_svg_ptr, out_svg_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("usvg panic during simplify".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Parse an SVG document and return its resolved width and height.
#[no_mangle]
pub unsafe extern "C" fn cp_usvg_size(
    svg_ptr: *const u8,
    svg_len: usize,
    out_w: *mut f32,
    out_h: *mut f32,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_err_ptr, out_err_len);
    if !out_w.is_null() {
        *out_w = 0.0;
    }
    if !out_h.is_null() {
        *out_h = 0.0;
    }

    let result = std::panic::catch_unwind(|| -> Result<(f32, f32), String> {
        let svg = read_utf8(svg_ptr, svg_len)?;
        let opt = Options::default();
        let resolvers = Resolvers::default();
        let tree = Tree::from_str(svg, &opt, &resolvers)
            .map_err(|e| format!("usvg parse error: {}", e))?;
        let sz = tree.size();
        Ok((sz.width(), sz.height()))
    });

    match result {
        Ok(Ok((w, h))) => {
            if !out_w.is_null() {
                *out_w = w;
            }
            if !out_h.is_null() {
                *out_h = h;
            }
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("usvg panic during size".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}
