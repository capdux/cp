use std::ptr;
use std::slice;
use std::sync::OnceLock;

use syntect::highlighting::ThemeSet;
use syntect::html::highlighted_html_for_string;
use syntect::parsing::SyntaxSet;

static DEFAULTS: OnceLock<(SyntaxSet, ThemeSet)> = OnceLock::new();

fn get_defaults() -> &'static (SyntaxSet, ThemeSet) {
    DEFAULTS.get_or_init(|| {
        (
            SyntaxSet::load_defaults_newlines(),
            ThemeSet::load_defaults(),
        )
    })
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
pub unsafe extern "C" fn cp_syntect_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_syntect_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "syntect-5.3.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Highlight source code to HTML using syntect's built-in Sublime Text syntaxes & themes.
#[no_mangle]
pub unsafe extern "C" fn cp_syntect_highlight_html(
    code_ptr: *const u8,
    code_len: usize,
    ext_ptr: *const u8,
    ext_len: usize,
    theme_ptr: *const u8,
    theme_len: usize,
    out_html_ptr: *mut *mut u8,
    out_html_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_html_ptr, out_html_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = read_utf8(code_ptr, code_len)?;
        let ext = read_utf8(ext_ptr, ext_len)?;
        let theme_name = read_utf8(theme_ptr, theme_len)?;

        let (ss, ts) = get_defaults();
        let syntax = ss
            .find_syntax_by_extension(ext)
            .or_else(|| ss.find_syntax_by_name(ext))
            .unwrap_or_else(|| ss.find_syntax_plain_text());

        let effective_theme = if theme_name.is_empty() {
            "base16-ocean.dark"
        } else {
            theme_name
        };
        let theme = ts
            .themes
            .get(effective_theme)
            .or_else(|| ts.themes.get("base16-ocean.dark"))
            .ok_or_else(|| format!("syntect theme not found: {}", effective_theme))?;

        highlighted_html_for_string(code, ss, syntax, theme)
            .map_err(|e| format!("syntect highlight error: {}", e))
    });

    match result {
        Ok(Ok(html)) => {
            write_out_string(html, out_html_ptr, out_html_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("syntect panic during highlight".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Return newline-separated list of built-in syntect theme names.
#[no_mangle]
pub unsafe extern "C" fn cp_syntect_list_themes(
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    write_out_empty(out_ptr, out_len);
    let (_, ts) = get_defaults();
    let mut names: Vec<&str> = ts.themes.keys().map(|s| s.as_str()).collect();
    names.sort_unstable();
    write_out_string(names.join("\n"), out_ptr, out_len);
    0
}
