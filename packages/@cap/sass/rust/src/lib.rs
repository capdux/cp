use std::ptr;
use std::slice;

use grass::{InputSyntax, Options, OutputStyle};
use serde::Deserialize;

#[derive(Deserialize, Default)]
struct SassOptions {
    #[serde(default)]
    compressed: bool,
    #[serde(default)]
    load_paths: Vec<String>,
    #[serde(default)]
    indented: Option<bool>,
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

fn build_grass_options<'a>(opts: &'a SassOptions) -> Options<'a> {
    let mut g = Options::default();
    if opts.compressed {
        g = g.style(OutputStyle::Compressed);
    } else {
        g = g.style(OutputStyle::Expanded);
    }
    if !opts.load_paths.is_empty() {
        g = g.load_paths(&opts.load_paths);
    }
    if let Some(indented) = opts.indented {
        g = g.input_syntax(if indented {
            InputSyntax::Sass
        } else {
            InputSyntax::Scss
        });
    }
    g
}

#[no_mangle]
pub unsafe extern "C" fn cp_sass_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_sass_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "grass-0.13.4";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Compile SCSS/Sass source string to CSS using Grass.
/// Thread-safe: pure per-call stack/heap state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_sass_compile(
    code_ptr: *const u8,
    code_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_css_ptr: *mut *mut u8,
    out_css_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_css_ptr, out_css_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = read_utf8(code_ptr, code_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: SassOptions = if opts_json.trim().is_empty() {
            SassOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid sass options json: {}", e))?
        };
        let grass_opts = build_grass_options(&opts);

        grass::from_string(code.to_string(), &grass_opts)
            .map_err(|e| format!("sass compile error: {}", e))
    });

    match result {
        Ok(Ok(css)) => {
            write_out_string(css, out_css_ptr, out_css_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "grass panic during sass compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

/// Compile an SCSS/Sass file from disk to CSS using Grass.
#[no_mangle]
pub unsafe extern "C" fn cp_sass_compile_file(
    path_ptr: *const u8,
    path_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_css_ptr: *mut *mut u8,
    out_css_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_css_ptr, out_css_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let path = read_utf8(path_ptr, path_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: SassOptions = if opts_json.trim().is_empty() {
            SassOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid sass options json: {}", e))?
        };
        let grass_opts = build_grass_options(&opts);

        grass::from_path(path, &grass_opts)
            .map_err(|e| format!("sass compile_file error: {}", e))
    });

    match result {
        Ok(Ok(css)) => {
            write_out_string(css, out_css_ptr, out_css_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "grass panic during sass compile_file".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
