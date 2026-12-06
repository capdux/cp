use std::path::{Path, PathBuf};
use std::ptr;
use std::slice;

use serde::Deserialize;
use undercoat::{compile_file, Options};

#[derive(Deserialize, Default)]
struct LessJsonOptions {
    #[serde(default)]
    source_map: bool,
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

fn resolve_less_import(from_file: &Path, href: &str, paths: &[PathBuf]) -> Option<PathBuf> {
    let with_ext = if href.ends_with(".less") || href.ends_with(".css") {
        href.to_string()
    } else {
        format!("{}.less", href)
    };
    if let Some(parent) = from_file.parent() {
        let cand = parent.join(&with_ext);
        if cand.is_file() {
            return Some(cand);
        }
    }
    for root in paths {
        let cand = root.join(&with_ext);
        if cand.is_file() {
            return Some(cand);
        }
    }
    None
}

fn inline_all_less_imports(from_file: &Path, src: &str, paths: &[PathBuf], depth: usize) -> String {
    if depth > 10 {
        return src.to_string();
    }
    let mut out = String::with_capacity(src.len() + 256);
    for line in src.lines() {
        let trimmed = line.trim();
        if trimmed.starts_with("@import ") {
            if let Some(q1) = trimmed.find(|c| c == '\'' || c == '"') {
                let quote = trimmed.as_bytes()[q1] as char;
                if let Some(q2_rel) = trimmed[q1 + 1..].find(quote) {
                    let href = &trimmed[q1 + 1..q1 + 1 + q2_rel];
                    if !href.starts_with("http://") && !href.starts_with("https://") {
                        if let Some(resolved) = resolve_less_import(from_file, href, paths) {
                            if let Ok(inner) = std::fs::read_to_string(&resolved) {
                                out.push_str(&inline_all_less_imports(&resolved, &inner, paths, depth + 1));
                                out.push('\n');
                                continue;
                            }
                        }
                    }
                }
            }
        }
        out.push_str(line);
        out.push('\n');
    }
    out
}

#[no_mangle]
pub unsafe extern "C" fn cp_less_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_less_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "less-undercoat-0.13.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Compile Less source string to CSS (+ optional SourceMap v3) using native Rust `undercoat`.
/// Thread-safe: pure per-call compilation state.
#[no_mangle]
pub unsafe extern "C" fn cp_less_compile(
    code_ptr: *const u8,
    code_len: usize,
    filename_ptr: *const u8,
    filename_len: usize,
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
        let filename = read_utf8(filename_ptr, filename_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let jopts: LessJsonOptions = if opts_json.trim().is_empty() {
            LessJsonOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid less options json: {}", e))?
        };

        let mut opts = Options::default();
        opts.source_map = jopts.source_map;
        opts.project_root = jopts.project_root;
        opts.paths = jopts
            .paths
            .into_iter()
            .map(|p| {
                let pb = PathBuf::from(&p);
                std::fs::canonicalize(&pb).unwrap_or(pb)
            })
            .collect();

        let effective_name = if filename.is_empty() {
            "input.less"
        } else if filename.ends_with(".less") {
            filename
        } else {
            "input.less"
        };

        let out = match compile_file(Path::new(effective_name), code, &opts) {
            Ok(o) => o,
            Err(first_err) => {
                let err_msg = format!("{}", first_err);
                if err_msg.contains("is undefined") {
                    // Workaround for undercoat 0.13.0: parametric mixins inside `@import (reference)`
                    // are not hoisted to the outer mixin scope. Pre-inline referenced mixin files
                    // with `(reference)` stripped (parametric mixins + vars emit 0 CSS).
                    let expanded = inline_all_less_imports(Path::new(effective_name), code, &opts.paths, 0);
                    compile_file(Path::new(effective_name), &expanded, &opts)
                        .map_err(|e| format!("less compile error: {}", e))?
                } else {
                    return Err(format!("less compile error: {}", err_msg));
                }
            }
        };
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
                "less panic during compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
