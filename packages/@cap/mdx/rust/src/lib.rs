use std::ptr;
use std::slice;

use mdxjs::Options;
use serde::Deserialize;

#[derive(Deserialize, Default)]
struct MdxCompileOptions {
    #[serde(default)]
    jsx: bool,
    #[serde(default)]
    development: bool,
    #[serde(default)]
    filepath: Option<String>,
}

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
pub unsafe extern "C" fn cp_mdx_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_mdx_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "mdxjs-1.0.4";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Compile MDX source string to JSX/JS using mdxjs-rs.
/// Thread-safe: pure per-call stack/heap state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_mdx_compile(
    code_ptr: *const u8,
    code_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_js_ptr: *mut *mut u8,
    out_js_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_js_ptr, out_js_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = read_utf8(code_ptr, code_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: MdxCompileOptions = if opts_json.trim().is_empty() {
            MdxCompileOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid mdx options json: {}", e))?
        };

        let mdx_opts = Options {
            jsx: opts.jsx,
            development: opts.development,
            filepath: opts.filepath,
            ..Options::default()
        };

        mdxjs::compile(code, &mdx_opts).map_err(|e| format!("mdx compile error: {}", e))
    });

    match result {
        Ok(Ok(js)) => {
            write_out_string(js, out_js_ptr, out_js_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "mdxjs panic during compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
