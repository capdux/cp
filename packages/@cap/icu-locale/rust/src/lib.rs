use icu_locale::{Locale, LocaleCanonicalizer, LocaleExpander};
use std::slice;

unsafe fn write_out(s: String, out_ptr: *mut *mut u8, out_len: *mut usize) {
    let mut b = s.into_bytes().into_boxed_slice();
    let ptr = b.as_mut_ptr();
    let len = b.len();
    std::mem::forget(b);
    *out_ptr = ptr;
    *out_len = len;
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"icu_locale 2.4.0";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_canonicalize(
    input_ptr: *const u8,
    input_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    let raw = std::str::from_utf8(slice::from_raw_parts(input_ptr, input_len)).unwrap_or("");
    let mut loc: Locale = match raw.parse() {
        Ok(l) => l,
        Err(_) => return -1,
    };
    let lc = LocaleCanonicalizer::new_extended();
    let _ = lc.canonicalize(&mut loc);
    write_out(loc.to_string(), out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_maximize(
    input_ptr: *const u8,
    input_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    let raw = std::str::from_utf8(slice::from_raw_parts(input_ptr, input_len)).unwrap_or("");
    let mut loc: Locale = match raw.parse() {
        Ok(l) => l,
        Err(_) => return -1,
    };
    let exp = LocaleExpander::new_extended();
    let _ = exp.maximize(&mut loc.id);
    write_out(loc.to_string(), out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_minimize(
    input_ptr: *const u8,
    input_len: usize,
    out_ptr: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    let raw = std::str::from_utf8(slice::from_raw_parts(input_ptr, input_len)).unwrap_or("");
    let mut loc: Locale = match raw.parse() {
        Ok(l) => l,
        Err(_) => return -1,
    };
    let exp = LocaleExpander::new_extended();
    let _ = exp.minimize(&mut loc.id);
    write_out(loc.to_string(), out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_free(ptr: *mut u8, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Box::from_raw(slice::from_raw_parts_mut(ptr, len));
    }
}
