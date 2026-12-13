use std::fmt::Write;
use std::ptr;
use std::slice;

use rustybuzz::{Face, UnicodeBuffer};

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
pub unsafe extern "C" fn cp_rustybuzz_free(ptr: *mut u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let slice_ptr = ptr::slice_from_raw_parts_mut(ptr, len);
    drop(Box::from_raw(slice_ptr));
}

#[no_mangle]
pub extern "C" fn cp_rustybuzz_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    const VER: &str = "rustybuzz-0.20.1";
    unsafe {
        if !out_ptr.is_null() {
            *out_ptr = VER.as_ptr();
        }
        if !out_len.is_null() {
            *out_len = VER.len();
        }
    }
}

/// Shape UTF-8 text with an OpenType/TrueType font, returning TSV lines:
/// `glyph_id\tcluster\tx_advance\ty_advance\tx_offset\ty_offset\n`
#[no_mangle]
pub unsafe extern "C" fn cp_rustybuzz_shape(
    font_ptr: *const u8,
    font_len: usize,
    face_index: u32,
    text_ptr: *const u8,
    text_len: usize,
    out_tsv_ptr: *mut *mut u8,
    out_tsv_len: *mut usize,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_tsv_ptr, out_tsv_len);
    write_out_empty(out_err_ptr, out_err_len);

    let result = std::panic::catch_unwind(|| -> Result<String, String> {
        if font_ptr.is_null() || font_len == 0 {
            return Err("empty font data".to_string());
        }
        let font_data = slice::from_raw_parts(font_ptr, font_len);
        let text = read_utf8(text_ptr, text_len)?;

        let face = Face::from_slice(font_data, face_index)
            .ok_or_else(|| "rustybuzz: failed to parse font face".to_string())?;
        let mut buffer = UnicodeBuffer::new();
        buffer.push_str(text);
        let output = rustybuzz::shape(&face, &[], buffer);

        let infos = output.glyph_infos();
        let positions = output.glyph_positions();
        let mut out = String::with_capacity(infos.len() * 32);
        for (info, pos) in infos.iter().zip(positions.iter()) {
            let _ = writeln!(
                out,
                "{}\t{}\t{}\t{}\t{}\t{}",
                info.glyph_id,
                info.cluster,
                pos.x_advance,
                pos.y_advance,
                pos.x_offset,
                pos.y_offset
            );
        }
        Ok(out)
    });

    match result {
        Ok(Ok(tsv)) => {
            write_out_string(tsv, out_tsv_ptr, out_tsv_len);
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("rustybuzz panic during shape".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}

/// Shape UTF-8 text and return aggregate metrics (glyph count, total x_advance, units_per_em).
#[no_mangle]
pub unsafe extern "C" fn cp_rustybuzz_measure(
    font_ptr: *const u8,
    font_len: usize,
    face_index: u32,
    text_ptr: *const u8,
    text_len: usize,
    out_glyph_count: *mut usize,
    out_total_x_advance: *mut i32,
    out_units_per_em: *mut u16,
    out_err_ptr: *mut *mut u8,
    out_err_len: *mut usize,
) -> i32 {
    write_out_empty(out_err_ptr, out_err_len);
    if !out_glyph_count.is_null() {
        *out_glyph_count = 0;
    }
    if !out_total_x_advance.is_null() {
        *out_total_x_advance = 0;
    }
    if !out_units_per_em.is_null() {
        *out_units_per_em = 0;
    }

    let result = std::panic::catch_unwind(|| -> Result<(usize, i32, u16), String> {
        if font_ptr.is_null() || font_len == 0 {
            return Err("empty font data".to_string());
        }
        let font_data = slice::from_raw_parts(font_ptr, font_len);
        let text = read_utf8(text_ptr, text_len)?;

        let face = Face::from_slice(font_data, face_index)
            .ok_or_else(|| "rustybuzz: failed to parse font face".to_string())?;
        let upem = face.units_per_em() as u16;
        let mut buffer = UnicodeBuffer::new();
        buffer.push_str(text);
        let output = rustybuzz::shape(&face, &[], buffer);

        let count = output.len();
        let total_x: i32 = output.glyph_positions().iter().map(|p| p.x_advance).sum();
        Ok((count, total_x, upem))
    });

    match result {
        Ok(Ok((count, total_x, upem))) => {
            if !out_glyph_count.is_null() {
                *out_glyph_count = count;
            }
            if !out_total_x_advance.is_null() {
                *out_total_x_advance = total_x;
            }
            if !out_units_per_em.is_null() {
                *out_units_per_em = upem;
            }
            0
        }
        Ok(Err(e)) => {
            write_out_string(e, out_err_ptr, out_err_len);
            1
        }
        Err(_) => {
            write_out_string("rustybuzz panic during measure".to_string(), out_err_ptr, out_err_len);
            2
        }
    }
}
