use std::ptr;
use std::slice;

use biome_js_formatter::context::JsFormatOptions;
use biome_js_parser::JsParserOptions;
use biome_json_formatter::context::JsonFormatOptions;
use biome_json_parser::JsonParserOptions;
use biome_languages::JsFileSource;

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
pub unsafe extern "C" fn cp_biome_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_biome_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "biome-0.7.3";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

fn infer_js_source(filename: &str) -> JsFileSource {
    let lower = filename.to_ascii_lowercase();
    if lower.ends_with(".tsx") {
        JsFileSource::tsx()
    } else if lower.ends_with(".ts") || lower.ends_with(".mts") || lower.ends_with(".cts") {
        JsFileSource::ts()
    } else if lower.ends_with(".jsx") {
        JsFileSource::jsx()
    } else if lower.ends_with(".cjs") {
        JsFileSource::js_script()
    } else {
        JsFileSource::js_module()
    }
}

/// Format JS/TS/JSX/TSX source code using Biome.
/// Returns 0 on success (formatted code written to out_code), non-zero on error.
#[no_mangle]
pub unsafe extern "C" fn cp_biome_format_js(
    code_ptr: *const u8,
    code_len: usize,
    filename_ptr: *const u8,
    filename_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_code_ptr, out_code_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = read_utf8(code_ptr, code_len)?;
        let filename = read_utf8(filename_ptr, filename_len)?;
        let source_type = infer_js_source(filename);

        let parsed = biome_js_parser::parse(code, source_type, JsParserOptions::default());
        if parsed.has_errors() {
            let errs: Vec<String> = parsed
                .diagnostics()
                .iter()
                .map(|d| format!("{:?}", d))
                .collect();
            return Err(format!("biome js parse error: {}", errs.join("; ")));
        }

        let options = JsFormatOptions::new(source_type);
        let formatted = biome_js_formatter::format_node(options, &parsed.syntax(), vec![])
            .map_err(|e| format!("biome js format error: {:?}", e))?;
        let printed = formatted
            .print()
            .map_err(|e| format!("biome js print error: {:?}", e))?;
        Ok(printed.into_code())
    });

    match result {
        Ok(Ok(formatted_code)) => {
            write_out_string(formatted_code, out_code_ptr, out_code_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "biome panic during js format".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}

/// Format JSON source code using Biome.
/// Returns 0 on success (formatted JSON written to out_code), non-zero on error.
#[no_mangle]
pub unsafe extern "C" fn cp_biome_format_json(
    code_ptr: *const u8,
    code_len: usize,
    out_code_ptr: *mut *mut u8,
    out_code_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_code_ptr, out_code_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        let code = read_utf8(code_ptr, code_len)?;
        let parsed = biome_json_parser::parse_json(code, JsonParserOptions::default());
        if parsed.has_errors() {
            let errs: Vec<String> = parsed
                .diagnostics()
                .iter()
                .map(|d| format!("{:?}", d))
                .collect();
            return Err(format!("biome json parse error: {}", errs.join("; ")));
        }

        let options = JsonFormatOptions::new();
        let formatted = biome_json_formatter::format_node(options, &parsed.syntax())
            .map_err(|e| format!("biome json format error: {:?}", e))?;
        let printed = formatted
            .print()
            .map_err(|e| format!("biome json print error: {:?}", e))?;
        Ok(printed.into_code())
    });

    match result {
        Ok(Ok(formatted_code)) => {
            write_out_string(formatted_code, out_code_ptr, out_code_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string(
                "biome panic during json format".to_string(),
                out_err_ptr,
                out_err_len,
            );
            2
        }
    }
}
