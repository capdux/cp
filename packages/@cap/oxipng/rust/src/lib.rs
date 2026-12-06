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
pub unsafe extern "C" fn cp_oxipng_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_oxipng_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "oxipng-10.2.1";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Losslessly optimize PNG bytes in memory using oxipng.
/// `level` is the optimization preset (0..=6, clamped to 6).
/// Thread-safe: pure per-call state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_oxipng_optimize(
    png_ptr: *const u8,
    png_len: usize,
    level: u8,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<Vec<u8>, String> {
        if png_len == 0 || png_ptr.is_null() {
            return Err("empty or null PNG input".to_string());
        }
        let data = slice::from_raw_parts(png_ptr, png_len);
        let preset = level.min(6);
        let opts = oxipng::Options::from_preset(preset);
        oxipng::optimize_from_memory(data, &opts)
            .map_err(|e| format!("oxipng optimize error: {}", e))
    });

    match result {
        Ok(Ok(out_bytes)) => {
            write_out_bytes(out_bytes, out_ptr, out_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "oxipng panic during optimize".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
