use std::path::Path;
use std::ptr;
use std::slice;

use lightningcss::bundler::{Bundler, FileProvider};
use lightningcss::stylesheet::{MinifyOptions, ParserOptions, PrinterOptions, StyleSheet};
use lightningcss::targets::{Browsers, Targets};
use parcel_sourcemap::SourceMap;
use serde::Deserialize;

#[derive(Deserialize, Default)]
struct LcssOptions {
    #[serde(default)]
    minify: bool,
    #[serde(default)]
    source_map: bool,
    #[serde(default)]
    targets: Option<String>,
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

fn parse_targets(query: &Option<String>) -> Result<Targets, String> {
    if let Some(q) = query {
        let trimmed = q.trim();
        if !trimmed.is_empty() {
            let browsers = Browsers::from_browserslist([trimmed])
                .map_err(|e| format!("invalid browserslist '{}': {:?}", trimmed, e))?;
            return Ok(Targets::from(browsers));
        }
    }
    Ok(Targets::default())
}

#[no_mangle]
pub unsafe extern "C" fn cp_lcss_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_lcss_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "lightningcss-1.0.0-alpha.72";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Transform and optionally minify CSS source code using LightningCSS.
/// Thread-safe: pure per-call stack/heap state, safe for multi-threaded CP pipelines.
#[no_mangle]
pub unsafe extern "C" fn cp_lcss_transform(
    code_ptr: *const u8,
    code_len: usize,
    filename_ptr: *const u8,
    filename_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_map_ptr: *mut *mut u8,
    out_map_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_code_ptr, out_code_len);
    write_out_empty(out_map_ptr, out_map_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(String, Option<String>), String> {
        let code = read_utf8(code_ptr, code_len)?;
        let filename = read_utf8(filename_ptr, filename_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: LcssOptions = if opts_json.trim().is_empty() {
            LcssOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid lightningcss options json: {}", e))?
        };
        let targets = parse_targets(&opts.targets)?;

        let parse_opts = ParserOptions {
            filename: filename.to_string(),
            error_recovery: true,
            ..ParserOptions::default()
        };
        let mut stylesheet = StyleSheet::parse(code, parse_opts)
            .map_err(|e| format!("css parse error: {}", e))?;

        if opts.minify {
            stylesheet
                .minify(MinifyOptions {
                    targets,
                    ..MinifyOptions::default()
                })
                .map_err(|e| format!("css minify error: {}", e))?;
        }

        let mut sm = if opts.source_map {
            let mut m = SourceMap::new(".");
            let _ = m.add_source(if filename.is_empty() { "input.css" } else { filename });
            let _ = m.set_source_content(0, code);
            Some(m)
        } else {
            None
        };

        let res = stylesheet
            .to_css(PrinterOptions {
                minify: opts.minify,
                targets,
                source_map: sm.as_mut(),
                ..PrinterOptions::default()
            })
            .map_err(|e| format!("css print error: {}", e))?;

        let map_json = if let Some(ref mut m) = sm {
            Some(
                m.to_json(None)
                    .map_err(|e| format!("sourcemap json error: {:?}", e))?,
            )
        } else {
            None
        };

        Ok((res.code, map_json))
    });

    match result {
        Ok(Ok((code, map))) => {
            write_out_string(code, out_code_ptr, out_code_len);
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
                "lightningcss panic during transform".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

/// Bundle CSS starting from an entry file path (resolving `@import` rules).
#[no_mangle]
pub unsafe extern "C" fn cp_lcss_bundle(
    entry_ptr: *const u8,
    entry_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_map_ptr: *mut *mut u8,
    out_map_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_code_ptr, out_code_len);
    write_out_empty(out_map_ptr, out_map_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<(String, Option<String>), String> {
        let entry = read_utf8(entry_ptr, entry_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: LcssOptions = if opts_json.trim().is_empty() {
            LcssOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid lightningcss options json: {}", e))?
        };
        let targets = parse_targets(&opts.targets)?;

        let fs = FileProvider::new();
        let mut sm = if opts.source_map {
            Some(SourceMap::new("."))
        } else {
            None
        };
        let mut bundler = Bundler::new(&fs, sm.as_mut(), ParserOptions::default());
        let mut stylesheet = bundler
            .bundle(Path::new(entry))
            .map_err(|e| format!("css bundle error: {}", e))?;

        if opts.minify {
            stylesheet
                .minify(MinifyOptions {
                    targets,
                    ..MinifyOptions::default()
                })
                .map_err(|e| format!("css minify error: {}", e))?;
        }

        let res = stylesheet
            .to_css(PrinterOptions {
                minify: opts.minify,
                targets,
                source_map: sm.as_mut(),
                ..PrinterOptions::default()
            })
            .map_err(|e| format!("css print error: {}", e))?;

        let map_json = if let Some(ref mut m) = sm {
            Some(
                m.to_json(None)
                    .map_err(|e| format!("sourcemap json error: {:?}", e))?,
            )
        } else {
            None
        };

        Ok((res.code, map_json))
    });

    match result {
        Ok(Ok((code, map))) => {
            write_out_string(code, out_code_ptr, out_code_len);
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
                "lightningcss panic during bundle".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
