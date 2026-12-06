use std::path::{Path, PathBuf};
use std::ptr;
use std::slice;

use serde::Deserialize;
use undercoat::{compile_file, Options};

#[derive(Deserialize, Default)]
struct SassJsonOptions {
    #[serde(default)]
    indented: bool,
    #[serde(default)]
    source_map: bool,
    #[serde(default)]
    load_paths: Vec<String>,
    #[serde(default)]
    paths: Vec<String>,
    #[serde(default)]
    project_root: Option<String>,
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

fn build_options(jopts: SassJsonOptions) -> Options {
    let mut opts = Options::default();
    opts.source_map = jopts.source_map;
    opts.project_root = jopts.project_root;
    let mut all_paths = jopts.load_paths;
    all_paths.extend(jopts.paths);
    opts.paths = all_paths
        .into_iter()
        .map(|p| {
            let pb = PathBuf::from(&p);
            std::fs::canonicalize(&pb).unwrap_or(pb)
        })
        .collect();
    opts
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
    const VER: &str = "sass-undercoat-0.13.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Compile SCSS/Sass source string to CSS (+ optional SourceMap v3) using native Rust `undercoat`.
#[no_mangle]
pub unsafe extern "C" fn cp_sass_compile(
    code_ptr: *const u8,
    code_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_css_ptr: *mut *mut u8,
    out_css_len: *mut usize,
    out_map_ptr: *mut *mut u8,
    out_map_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_css_ptr, out_css_len);
    write_out_empty(out_map_ptr, out_map_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(String, Option<String>), String> {
        let code = read_utf8(code_ptr, code_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let jopts: SassJsonOptions = if opts_json.trim().is_empty() {
            SassJsonOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid sass options json: {}", e))?
        };
        let fname = if jopts.indented { "input.sass" } else { "input.scss" };
        let opts = build_options(jopts);

        let out = compile_file(Path::new(fname), code, &opts)
            .map_err(|e| format!("sass compile error: {}", e))?;
        Ok((out.css, out.map))
    });

    match result {
        Ok(Ok((css, map))) => {
            write_out_string(css, out_css_ptr, out_css_len);
            if let Some(m) = map {
                write_out_string(m, out_map_ptr, out_map_len);
            }
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "sass panic during compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

/// Compile an SCSS/Sass file from disk to CSS (+ optional SourceMap v3) using native Rust `undercoat`.
#[no_mangle]
pub unsafe extern "C" fn cp_sass_compile_file(
    path_ptr: *const u8,
    path_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_css_ptr: *mut *mut u8,
    out_css_len: *mut usize,
    out_map_ptr: *mut *mut u8,
    out_map_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_css_ptr, out_css_len);
    write_out_empty(out_map_ptr, out_map_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(String, Option<String>), String> {
        let path_str = read_utf8(path_ptr, path_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let jopts: SassJsonOptions = if opts_json.trim().is_empty() {
            SassJsonOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid sass options json: {}", e))?
        };
        let opts = build_options(jopts);
        let code = std::fs::read_to_string(path_str)
            .map_err(|e| format!("failed to read '{}': {}", path_str, e))?;

        let out = compile_file(Path::new(path_str), &code, &opts)
            .map_err(|e| format!("sass compile error: {}", e))?;
        Ok((out.css, out.map))
    });

    match result {
        Ok(Ok((css, map))) => {
            write_out_string(css, out_css_ptr, out_css_len);
            if let Some(m) = map {
                write_out_string(m, out_map_ptr, out_map_len);
            }
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "sass panic during compile_file".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
