#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_data_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"icu_segmenter_data 2.4.0";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_data_cldr_tag(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = icu_segmenter_data::cldr_tag!().as_bytes();
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_data_lstm_tag(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = icu_segmenter_data::segmenter_lstm_tag!().as_bytes();
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub extern "C" fn cp_icu_segmenter_data_has_baked_provider() -> i32 {
    if !icu_segmenter_data::segmenter_lstm_tag!().is_empty() { 1 } else { 0 }
}
