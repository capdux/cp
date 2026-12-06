use std::io::Write;
use std::ptr;
use std::slice;
use std::sync::{Arc, Mutex};

use swc::config::{JsMinifyOptions, Options};
use swc::{Compiler, JsMinifyExtras};
use swc_common::errors::Handler;
use swc_common::{FileName, Globals, SourceMap, GLOBALS};

#[derive(Clone, Default)]
struct SharedWriter(Arc<Mutex<Vec<u8>>>);

impl Write for SharedWriter {
    fn write(&mut self, buf: &[u8]) -> std::io::Result<usize> {
        if let Ok(mut guard) = self.0.lock() {
            guard.extend_from_slice(buf);
        }
        Ok(buf.len())
    }
    fn flush(&mut self) -> std::io::Result<()> {
        Ok(())
    }
}

impl SharedWriter {
    fn into_string(&self) -> String {
        self.0
            .lock()
            .map(|g| String::from_utf8_lossy(&g).into_owned())
            .unwrap_or_default()
    }
}

/// Helper: convert a Rust String into a leaked heap buffer (ptr, len) freed via `cp_swc_free`.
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

/// Free a buffer previously returned by `cp_swc_transform` or `cp_swc_minify`.
#[no_mangle]
pub unsafe extern "C" fn cp_swc_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

/// Return static SWC version string (not heap allocated; do not free).
#[no_mangle]
pub extern "C" fn cp_swc_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "swc-61.0.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Transform JS/TS/JSX/TSX source code using SWC.
/// Thread-safe: creates a per-call SourceMap + Globals so multiple CP OS threads can call concurrently with zero lock contention.
/// Returns 0 on success, non-zero on error (error message written to out_err_ptr/out_err_len).
#[no_mangle]
pub unsafe extern "C" fn cp_swc_transform(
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

        let mut opts: Options = if opts_json.trim().is_empty() {
            Options::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid swc options json: {}", e))?
        };
        if opts.filename.is_empty() && !filename.is_empty() {
            opts.filename = filename.to_string();
        }

        let cm: Arc<SourceMap> = Default::default();
        let compiler = Compiler::new(cm.clone());
        let fm = cm.new_source_file(
            Arc::new(if filename.is_empty() {
                FileName::Anon
            } else {
                FileName::Custom(filename.to_string())
            }),
            code.to_string(),
        );

        let globals = Globals::new();
        GLOBALS.set(&globals, || {
            let writer = SharedWriter::default();
            let handler = Handler::with_emitter_writer(Box::new(writer.clone()), Some(cm.clone()));
            match compiler.process_js_file(fm, &handler, &opts) {
                Ok(out) => Ok((out.code, out.map)),
                Err(e) => {
                    let diag = writer.into_string();
                    if diag.trim().is_empty() {
                        Err(format!("{:#}", e))
                    } else {
                        Err(format!("{:#}\n{}", e, diag))
                    }
                }
            }
        })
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
            write_out_string("swc panic during transform".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Minify JS source code using SWC.
/// Thread-safe: creates a per-call SourceMap + Globals.
/// Returns 0 on success, non-zero on error.
#[no_mangle]
pub unsafe extern "C" fn cp_swc_minify(
    code_ptr: *const u8,
    code_len: usize,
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
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: JsMinifyOptions = if opts_json.trim().is_empty() {
            serde_json::from_str(r#"{"compress":true,"mangle":true}"#)
                .map_err(|e| format!("default minify options failed: {}", e))?
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid minify options json: {}", e))?
        };

        let cm: Arc<SourceMap> = Default::default();
        let compiler = Compiler::new(cm.clone());
        let fm = cm.new_source_file(Arc::new(FileName::Anon), code.to_string());

        let globals = Globals::new();
        GLOBALS.set(&globals, || {
            let writer = SharedWriter::default();
            let handler = Handler::with_emitter_writer(Box::new(writer.clone()), Some(cm.clone()));
            match compiler.minify(fm, &handler, &opts, JsMinifyExtras::default()) {
                Ok(out) => Ok((out.code, out.map)),
                Err(e) => {
                    let diag = writer.into_string();
                    if diag.trim().is_empty() {
                        Err(format!("{:#}", e))
                    } else {
                        Err(format!("{:#}\n{}", e, diag))
                    }
                }
            }
        })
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
            write_out_string("swc panic during minify".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}
