use std::ptr;
use std::slice;

use minify_html::Cfg;
use serde::Deserialize;

#[derive(Deserialize)]
struct MhtmlOptions {
    #[serde(default = "default_true")]
    minify_js: bool,
    #[serde(default = "default_true")]
    minify_css: bool,
    #[serde(default)]
    keep_comments: bool,
    #[serde(default)]
    keep_closing_tags: bool,
    #[serde(default)]
    minify_doctype: bool,
}

fn default_true() -> bool {
    true
}

impl Default for MhtmlOptions {
    fn default() -> Self {
        Self {
            minify_js: true,
            minify_css: true,
            keep_comments: false,
            keep_closing_tags: false,
            minify_doctype: false,
        }
    }
}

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

unsafe fn read_bytes<'a>(ptr: *const u8, len: usize) -> Result<&'a [u8], String> {
    if len == 0 {
        return Ok(&[]);
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    Ok(slice::from_raw_parts(ptr, len))
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    let bytes = read_bytes(ptr, len)?;
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

#[no_mangle]
pub unsafe extern "C" fn cp_mhtml_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_mhtml_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "minify-html-0.18.1";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Minify HTML (including inline `<script>` JS and inline `<style>` CSS) using minify-html.
/// Thread-safe: pure per-call stack/heap state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_mhtml_minify(
    code_ptr: *const u8,
    code_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_code_ptr, out_code_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<Vec<u8>, String> {
        let code = read_bytes(code_ptr, code_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: MhtmlOptions = if opts_json.trim().is_empty() {
            MhtmlOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid minify-html options json: {}", e))?
        };

        let mut cfg = Cfg::new();
        cfg.minify_js = opts.minify_js;
        cfg.minify_css = opts.minify_css;
        cfg.keep_comments = opts.keep_comments;
        cfg.keep_closing_tags = opts.keep_closing_tags;
        cfg.minify_doctype = opts.minify_doctype;

        Ok(minify_html::minify(code, &cfg))
    });

    match result {
        Ok(Ok(minified)) => {
            write_out_bytes(minified, out_code_ptr, out_code_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "minify-html panic during minify".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
