use std::ptr;
use std::slice;
use std::sync::Arc;

use rspack::builder::{Builder as _, Devtool};
use rspack_core::{Compiler, Mode, OutputOptions};
use rspack_paths::Utf8PathBuf;
use rspack_tasks::{within_compiler_context, CompilerContext};
use serde::{Deserialize, Serialize};

#[derive(Deserialize)]
struct RspackBuildConfig {
    context: String,
    #[serde(default = "default_entry_name")]
    entry_name: String,
    entry: String,
    #[serde(default)]
    output_path: Option<String>,
    #[serde(default)]
    output_filename: Option<String>,
    #[serde(default = "default_mode")]
    mode: String,
    #[serde(default)]
    sourcemap: bool,
    #[serde(default = "default_true")]
    emit_files: bool,
}

fn default_entry_name() -> String {
    "main".to_string()
}

fn default_mode() -> String {
    "production".to_string()
}

fn default_true() -> bool {
    true
}

#[derive(Serialize)]
struct RspackAssetInfo {
    name: String,
    size: usize,
}

#[derive(Serialize)]
struct RspackBuildReport {
    ok: bool,
    asset_count: usize,
    assets: Vec<RspackAssetInfo>,
    errors: Vec<String>,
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
pub unsafe extern "C" fn cp_rspack_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_rspack_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "rspack-native-1.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Run a full native Rust Rspack bundle from JSON config:
/// `{ "context": "/abs/dir", "entry": "./src/index.js", "output_path": "/abs/dist", "output_filename": "bundle.js", "mode": "production", "sourcemap": true }`
/// Returns 0 on success (report JSON written to out_json), non-zero on error.
#[no_mangle]
pub unsafe extern "C" fn cp_rspack_build(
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
        let cfg: RspackBuildConfig = serde_json::from_str(cfg_str)
            .map_err(|e| format!("invalid rspack config json: {}", e))?;

        let rt = tokio::runtime::Builder::new_multi_thread()
            .enable_all()
            .build()
            .map_err(|e| format!("failed to create tokio runtime: {}", e))?;

        let report = rt.block_on(async move {
            let ctx = Arc::new(CompilerContext::new());
            within_compiler_context(ctx, async move {
                let abs_context = std::fs::canonicalize(&cfg.context)
                    .map_err(|e| format!("invalid context '{}': {}", cfg.context, e))?;
                let utf8_ctx = Utf8PathBuf::from_path_buf(abs_context.clone())
                    .map_err(|_| "context path is not valid utf-8".to_string())?;

                let mode = match cfg.mode.as_str() {
                    "development" | "dev" => Mode::Development,
                    "none" => Mode::None,
                    _ => Mode::Production,
                };

                let mut builder = Compiler::builder();
                builder
                    .context(utf8_ctx.clone())
                    .entry(&cfg.entry_name, &cfg.entry)
                    .mode(mode);

                if cfg.sourcemap {
                    builder.devtool(Devtool::SourceMap);
                }

                let mut out_builder = OutputOptions::builder();
                let resolved_out_dir = if let Some(ref p) = cfg.output_path {
                    let pb = std::path::PathBuf::from(p);
                    let abs = if pb.is_absolute() {
                        pb
                    } else {
                        abs_context.join(pb)
                    };
                    std::fs::create_dir_all(&abs)
                        .map_err(|e| format!("failed to create output_path: {}", e))?;
                    Utf8PathBuf::from_path_buf(abs)
                        .map_err(|_| "output_path is not valid utf-8".to_string())?
                } else {
                    utf8_ctx.join("dist")
                };
                out_builder.path(resolved_out_dir.clone());
                if let Some(ref fname) = cfg.output_filename {
                    out_builder.filename(fname.as_str().into());
                }
                builder.output(out_builder);

                let mut compiler = builder
                    .build()
                    .map_err(|e| format!("rspack builder error: {:?}", e))?;

                if cfg.emit_files {
                    compiler
                        .run()
                        .await
                        .map_err(|e| format!("rspack run error: {:?}", e))?;
                } else {
                    compiler
                        .build()
                        .await
                        .map_err(|e| format!("rspack build error: {:?}", e))?;
                }

                let errors: Vec<String> = compiler
                    .compilation
                    .get_errors()
                    .map(|e| format!("{:?}", e))
                    .collect();

                let mut assets: Vec<RspackAssetInfo> = compiler
                    .compilation
                    .assets()
                    .iter()
                    .map(|(name, asset)| {
                        let size = asset
                            .source
                            .as_ref()
                            .map(|s| s.size())
                            .unwrap_or(0);
                        RspackAssetInfo {
                            name: name.clone(),
                            size,
                        }
                    })
                    .collect();
                assets.sort_by(|a, b| a.name.cmp(&b.name));

                let ok = errors.is_empty();
                Ok::<RspackBuildReport, String>(RspackBuildReport {
                    ok,
                    asset_count: assets.len(),
                    assets,
                    errors,
                })
            })
            .await
        })?;

        if !report.ok {
            return Err(report.errors.join("\n"));
        }
        serde_json::to_string(&report)
            .map_err(|e| format!("failed to serialize rspack report: {}", e))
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
                "rspack panic during build".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
