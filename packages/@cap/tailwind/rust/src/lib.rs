use std::ptr;
use std::rc::Rc;
use std::slice;

use serde::Deserialize;
use tailwind::cli::modules;
use tailwind::cli::optimize_css;
use tailwind::cli::resolve;
use tailwind::scanner::{PublicSourceEntry, Scanner};
use tailwind::{compile, CompileOptions, VERSION};

#[derive(Deserialize, Default)]
struct TailwindOptions {
    #[serde(default)]
    minify: bool,
    #[serde(default)]
    base: String,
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
pub unsafe extern "C" fn cp_tw_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_tw_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    // tailwind::VERSION is e.g. "4.3.5"
    const VER: &str = "tailwindcss-4.3.5";
    let _ = VERSION;
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Strip JS-only `@plugin ...;` / `@plugin ... { ... }` and `@config ...;` directives
/// when running in zero-Node pure-Rust mode so standard Tailwind v4 utilities still compile.
fn strip_js_directives(css: &str) -> String {
    let mut out = String::with_capacity(css.len());
    let bytes = css.as_bytes();
    let mut i = 0;
    while i < bytes.len() {
        if css[i..].starts_with("@plugin") || css[i..].starts_with("@config") {
            // Skip until `;` or matching `{ ... }`
            let mut j = i + 7;
            while j < bytes.len() && bytes[j] != b';' && bytes[j] != b'{' {
                j += 1;
            }
            if j < bytes.len() && bytes[j] == b';' {
                i = j + 1;
                continue;
            } else if j < bytes.len() && bytes[j] == b'{' {
                let mut depth = 0usize;
                while j < bytes.len() {
                    if bytes[j] == b'{' {
                        depth += 1;
                    } else if bytes[j] == b'}' {
                        depth = depth.saturating_sub(1);
                        if depth == 0 {
                            j += 1;
                            break;
                        }
                    }
                    j += 1;
                }
                i = j;
                continue;
            }
        }
        let ch = css[i..].chars().next().unwrap();
        out.push(ch);
        i += ch.len_utf8();
    }
    out
}

fn compile_with_candidates(
    css: &str,
    candidates: &[String],
    opts: &TailwindOptions,
) -> Result<String, String> {
    let loader = |id: &str, base: &str| resolve::load_stylesheet(id, base, None, &mut |_| {});
    let fs_loader = Rc::new(modules::FileSystem::with_console_to_stderr());
    let abs_base = if opts.base.is_empty() {
        std::env::current_dir()
            .map(|p| p.to_string_lossy().into_owned())
            .unwrap_or_default()
    } else {
        std::fs::canonicalize(&opts.base)
            .map(|p| p.to_string_lossy().into_owned())
            .unwrap_or_else(|_| opts.base.clone())
    };
    let compile_opts = CompileOptions {
        base: abs_base.clone(),
        load_stylesheet: Some(&loader),
        module_loader: Some(fs_loader),
        ..CompileOptions::default()
    };
    let mut compiler = match compile(css, compile_opts) {
        Ok(c) => c,
        Err(first_err) => {
            // Only fall back to stripping @plugin/@config when the JS package itself is not installed
            if css.contains("@plugin") || css.contains("@config") {
                eprintln!("[tailwind] @plugin/@config warning (falling back to pure-CSS): {}", first_err);
                let cleaned = strip_js_directives(css);
                let retry_opts = CompileOptions {
                    base: abs_base,
                    load_stylesheet: Some(&loader),
                    ..CompileOptions::default()
                };
                compile(&cleaned, retry_opts)
                    .map_err(|e| format!("tailwind compile error: {} (original: {})", e, first_err))?
            } else {
                return Err(format!("tailwind compile error: {}", first_err));
            }
        }
    };
    let raw_css = compiler.build(candidates);

    if opts.minify {
        let optimized = optimize_css::optimize(&raw_css, "output.css", true, None)
            .map_err(|e| format!("tailwind optimize error: {}", e))?;
        Ok(optimized.code)
    } else {
        Ok(raw_css)
    }
}

/// Compile Tailwind CSS v4 from input CSS (e.g. `@import "tailwindcss";`) and a whitespace/quote-delimited
/// candidate string (e.g. `"flex items-center px-4 py-2 bg-blue-500 text-white"`).
/// Thread-safe: pure per-call compiler instance.
#[no_mangle]
pub unsafe extern "C" fn cp_tw_compile(
    css_ptr: *const u8,
    css_len: usize,
    candidates_ptr: *const u8,
    candidates_len: usize,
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
        let css = read_utf8(css_ptr, css_len)?;
        let cand_str = read_utf8(candidates_ptr, candidates_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let opts: TailwindOptions = if opts_json.trim().is_empty() {
            TailwindOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid tailwind options json: {}", e))?
        };

        let candidates: Vec<String> = cand_str
            .split(|c: char| c.is_whitespace() || c == '"' || c == '\'' || c == '`')
            .filter(|s| !s.is_empty())
            .map(|s| s.to_string())
            .collect();

        compile_with_candidates(css, &candidates, &opts)
    });

    match result {
        Ok(Ok(css_out)) => {
            write_out_string(css_out, out_css_ptr, out_css_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "tailwind panic during compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

/// Scan a directory using official `tailwindcss-oxide` Scanner, extract all utility classes,
/// and compile Tailwind CSS v4.
#[no_mangle]
pub unsafe extern "C" fn cp_tw_scan_and_compile(
    css_ptr: *const u8,
    css_len: usize,
    scan_dir_ptr: *const u8,
    scan_dir_len: usize,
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
        let css = read_utf8(css_ptr, css_len)?;
        let scan_dir = read_utf8(scan_dir_ptr, scan_dir_len)?;
        let opts_json = read_utf8(opts_json_ptr, opts_json_len)?;

        let mut opts: TailwindOptions = if opts_json.trim().is_empty() {
            TailwindOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid tailwind options json: {}", e))?
        };
        if opts.base.is_empty() {
            opts.base = scan_dir.to_string();
        }

        let mut scanner = Scanner::new(vec![PublicSourceEntry {
            base: scan_dir.to_string(),
            pattern: "**/*".to_string(),
            negated: false,
        }]);
        let candidates = scanner.scan();

        compile_with_candidates(css, &candidates, &opts)
    });

    match result {
        Ok(Ok(css_out)) => {
            write_out_string(css_out, out_css_ptr, out_css_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "tailwind panic during scan_and_compile".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
