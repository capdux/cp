use std::path::PathBuf;
use std::ptr;
use std::slice;

use rolldown::{Bundler, BundlerOptions, InputItem, OutputFormat, RawMinifyOptions};
use serde::{Deserialize, Serialize};

#[derive(Deserialize)]
struct RolldownBundleConfig {
    cwd: String,
    input: String,
    #[serde(default = "default_dir")]
    dir: String,
    #[serde(default = "default_format")]
    format: String,
    #[serde(default)]
    minify: bool,
}

fn default_dir() -> String {
    "dist".to_string()
}

fn default_format() -> String {
    "esm".to_string()
}

#[derive(Serialize)]
struct RolldownAssetInfo {
    filename: String,
    size: usize,
}

#[derive(Serialize)]
struct RolldownBundleReport {
    ok: bool,
    asset_count: usize,
    assets: Vec<RolldownAssetInfo>,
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
pub unsafe extern "C" fn cp_rolldown_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_rolldown_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "rolldown-1.3.2";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Run a full native Rust Rolldown bundle from JSON config:
/// `{ "cwd": "...", "input": "./src/index.js", "dir": "dist", "format": "esm", "minify": true }`
/// Returns 0 on success (report JSON written to out_json), non-zero on error.
#[no_mangle]
pub unsafe extern "C" fn cp_rolldown_bundle(
    config_json_ptr: *const u8,
    config_json_len: usize,
    out_json_ptr: *mut *mut u8,
    out_json_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_json_ptr, out_json_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let cfg_str = read_utf8(config_json_ptr, config_json_len)?;
        let cfg: RolldownBundleConfig = serde_json::from_str(cfg_str)
            .map_err(|e| format!("invalid rolldown config json: {}", e))?;

        let abs_cwd = std::fs::canonicalize(&cfg.cwd)
            .map_err(|e| format!("invalid cwd '{}': {}", cfg.cwd, e))?;

        let format = match cfg.format.as_str() {
            "cjs" | "commonjs" => OutputFormat::Cjs,
            "iife" => OutputFormat::Iife,
            _ => OutputFormat::Esm,
        };

        let rt = tokio::runtime::Builder::new_multi_thread()
            .enable_all()
            .build()
            .map_err(|e| format!("failed to create tokio runtime: {}", e))?;

        let report = rt.block_on(async move {
            let options = BundlerOptions {
                input: Some(vec![InputItem {
                    name: None,
                    import: cfg.input,
                }]),
                cwd: Some(PathBuf::from(abs_cwd)),
                dir: Some(cfg.dir),
                format: Some(format),
                minify: if cfg.minify {
                    Some(RawMinifyOptions::Bool(true))
                } else {
                    None
                },
                ..Default::default()
            };

            let mut bundler = Bundler::new(options)
                .map_err(|e| format!("rolldown bundler init error: {:?}", e))?;
            let output = bundler
                .write()
                .await
                .map_err(|e| format!("rolldown write error: {:?}", e))?;

            let mut assets: Vec<RolldownAssetInfo> = output
                .assets
                .iter()
                .map(|a| RolldownAssetInfo {
                    filename: a.filename().to_string(),
                    size: a.content_as_bytes().len(),
                })
                .collect();
            assets.sort_by(|a, b| a.filename.cmp(&b.filename));

            Ok::<RolldownBundleReport, String>(RolldownBundleReport {
                ok: true,
                asset_count: assets.len(),
                assets,
            })
        })?;

        serde_json::to_string(&report)
            .map_err(|e| format!("failed to serialize rolldown report: {}", e))
    });

    match result {
        Ok(Ok(json)) => {
            write_out_string(json, out_json_ptr, out_json_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "rolldown panic during bundle".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
