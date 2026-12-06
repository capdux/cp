use std::path::Path;
use std::ptr;
use std::slice;

use oxc_allocator::Allocator;
use oxc_formatter::{
    ArrowParentheses, BracketSpacing, JsFormatOptions, QuoteStyle, Semicolons, TrailingCommas,
};
use oxc_formatter_core::{IndentStyle, IndentWidth, LineWidth};
use oxc_parser::Source;
use oxc_span::SourceType;
use serde::Deserialize;

#[derive(Deserialize, Default)]
#[serde(rename_all = "camelCase")]
struct OxfmtJsonOptions {
    #[serde(default)]
    print_width: Option<u16>,
    #[serde(default)]
    tab_width: Option<u8>,
    #[serde(default)]
    use_tabs: Option<bool>,
    #[serde(default)]
    semi: Option<bool>,
    #[serde(default)]
    single_quote: Option<bool>,
    #[serde(default)]
    jsx_single_quote: Option<bool>,
    #[serde(default)]
    bracket_spacing: Option<bool>,
    #[serde(default)]
    trailing_comma: Option<String>,
    #[serde(default)]
    arrow_parens: Option<String>,
}

fn build_options(j: OxfmtJsonOptions) -> JsFormatOptions {
    let mut opts = JsFormatOptions::default();
    if let Some(w) = j.print_width {
        if let Ok(lw) = LineWidth::try_from(w) {
            opts.line_width = lw;
        }
    }
    if let Some(tw) = j.tab_width {
        if let Ok(iw) = IndentWidth::try_from(tw) {
            opts.indent_width = iw;
        }
    }
    if let Some(ut) = j.use_tabs {
        opts.indent_style = if ut {
            IndentStyle::Tab
        } else {
            IndentStyle::Space
        };
    }
    if let Some(s) = j.semi {
        opts.semicolons = if s {
            Semicolons::Always
        } else {
            Semicolons::AsNeeded
        };
    }
    if let Some(sq) = j.single_quote {
        opts.quote_style = if sq {
            QuoteStyle::Single
        } else {
            QuoteStyle::Double
        };
    }
    if let Some(jsq) = j.jsx_single_quote {
        opts.jsx_quote_style = if jsq {
            QuoteStyle::Single
        } else {
            QuoteStyle::Double
        };
    }
    if let Some(bs) = j.bracket_spacing {
        opts.bracket_spacing = BracketSpacing::from(bs);
    }
    if let Some(tc) = j.trailing_comma {
        opts.trailing_commas = match tc.as_str() {
            "none" => TrailingCommas::None,
            "es5" => TrailingCommas::Es5,
            _ => TrailingCommas::All,
        };
    }
    if let Some(ap) = j.arrow_parens {
        opts.arrow_parentheses = match ap.as_str() {
            "avoid" | "as-needed" => ArrowParentheses::AsNeeded,
            _ => ArrowParentheses::Always,
        };
    }
    opts
}

unsafe fn write_out_string(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    if out_ptr.is_null() || out_len.is_null() {
        return;
    }
    let mut boxed: Box<[u8]> = s.into_bytes().into_boxed_slice();
    let len = boxed.len();
    let ptr = boxed.as_mut_ptr();
    std::mem::forget(boxed);
    unsafe {
        *out_ptr = ptr;
        *out_len = len;
    }
}

unsafe fn write_out_empty(out_ptr: *mut *mut u8, out_len: *mut usize) {
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = ptr::null_mut();
        }
        if !out_len.is_null() {
            *out_len = 0;
        }
    }
}

unsafe fn read_utf8<'a>(ptr: *const u8, len: usize) -> Result<&'a str, String> {
    if len == 0 {
        return Ok("");
    }
    if ptr.is_null() {
        return Err("null pointer with non-zero length".to_string());
    }
    let bytes = unsafe { slice::from_raw_parts(ptr, len) };
    std::str::from_utf8(bytes).map_err(|e| format!("invalid utf-8: {}", e))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn cp_oxfmt_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    unsafe {
        drop(Box::from_raw(slice_ptr));
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn cp_oxfmt_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "oxfmt-0.81.0";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Format JS/TS/JSX/TSX source code using official `oxc_formatter` (Oxfmt).
/// Thread-safe: pure per-call arena allocator.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn cp_oxfmt_format(
    code_ptr: *const u8,
    code_len: usize,
    filename_ptr: *const u8,
    filename_len: usize,
    opts_json_ptr: *const u8,
    opts_json_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    unsafe {
        write_out_empty(out_code_ptr, out_code_len);
        write_out_empty(out_err_ptr, out_err_len);
    }

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = unsafe { read_utf8(code_ptr, code_len)? };
        let filename = unsafe { read_utf8(filename_ptr, filename_len)? };
        let opts_json = unsafe { read_utf8(opts_json_ptr, opts_json_len)? };

        let jopts: OxfmtJsonOptions = if opts_json.trim().is_empty() {
            OxfmtJsonOptions::default()
        } else {
            serde_json::from_str(opts_json)
                .map_err(|e| format!("invalid oxfmt options json: {}", e))?
        };
        let opts = build_options(jopts);

        let effective_name = if filename.is_empty() { "input.ts" } else { filename };
        let source_type = SourceType::from_path(Path::new(effective_name)).unwrap_or_default();

        let allocator = Allocator::default();
        let source = Source::from_str(code, source_type, &allocator);
        let (formatted, _) = oxc_formatter::format(source, opts)
            .map_err(|(diag, _)| format!("oxfmt parse error: {}", diag))?;
        let printed = formatted
            .print()
            .map_err(|e| format!("oxfmt print error: {}", e))?;
        Ok(printed.into_code())
    });

    match result {
        Ok(Ok(formatted)) => {
            unsafe { write_out_string(formatted, out_code_ptr, out_code_len) };
            0
        }
        Ok(Err(e)) => {
            unsafe { write_out_string(e, out_err_ptr, out_err_len) };
            1
        }
        Err(_) => {
            unsafe {
                write_out_string(
                    "oxfmt panic during format".to_string(),
                    out_err_ptr,
                    out_err_len,
                );
            }
            2
        }
    }
}
