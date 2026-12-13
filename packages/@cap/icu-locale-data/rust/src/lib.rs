#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_data_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"icu_locale_data 2.4.0";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_data_cldr_tag(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = icu_locale_data::cldr_tag!().as_bytes();
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_locale_data_unicode_tag(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = icu_locale_data::unicode_tag!().as_bytes();
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub extern "C" fn cp_icu_locale_data_has_baked_provider() -> i32 {
    if !icu_locale_data::cldr_tag!().is_empty() { 1 } else { 0 }
}
