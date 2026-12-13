use icu_segmenter::{GraphemeClusterSegmenter, LineSegmenter, SentenceSegmenter, WordSegmenter};
use std::slice;

unsafe fn write_offsets(offsets: Vec<usize>, out_ptr: *mut *mut usize, out_len: *mut usize) {
    let mut b = offsets.into_boxed_slice();
    let ptr = b.as_mut_ptr();
    let len = b.len();
    std::mem::forget(b);
    *out_ptr = ptr;
    *out_len = len;
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_version(out_ptr: *mut *const u8, out_len: *mut usize) {
    let v = b"icu_segmenter 2.4.0";
    *out_ptr = v.as_ptr();
    *out_len = v.len();
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_grapheme_breaks(
    text_ptr: *const u8,
    text_len: usize,
    out_ptr: *mut *mut usize,
    out_len: *mut usize,
) -> i32 {
    let s = match std::str::from_utf8(slice::from_raw_parts(text_ptr, text_len)) {
        Ok(v) => v,
        Err(_) => return -1,
    };
    let seg = GraphemeClusterSegmenter::new();
    let breaks: Vec<usize> = seg.segment_str(s).collect();
    write_offsets(breaks, out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_word_breaks(
    text_ptr: *const u8,
    text_len: usize,
    out_ptr: *mut *mut usize,
    out_len: *mut usize,
) -> i32 {
    let s = match std::str::from_utf8(slice::from_raw_parts(text_ptr, text_len)) {
        Ok(v) => v,
        Err(_) => return -1,
    };
    let seg = WordSegmenter::new_auto(Default::default());
    let breaks: Vec<usize> = seg.segment_str(s).collect();
    write_offsets(breaks, out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_sentence_breaks(
    text_ptr: *const u8,
    text_len: usize,
    out_ptr: *mut *mut usize,
    out_len: *mut usize,
) -> i32 {
    let s = match std::str::from_utf8(slice::from_raw_parts(text_ptr, text_len)) {
        Ok(v) => v,
        Err(_) => return -1,
    };
    let seg = SentenceSegmenter::new(Default::default());
    let breaks: Vec<usize> = seg.segment_str(s).collect();
    write_offsets(breaks, out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_line_breaks(
    text_ptr: *const u8,
    text_len: usize,
    out_ptr: *mut *mut usize,
    out_len: *mut usize,
) -> i32 {
    let s = match std::str::from_utf8(slice::from_raw_parts(text_ptr, text_len)) {
        Ok(v) => v,
        Err(_) => return -1,
    };
    let seg = LineSegmenter::new_auto(Default::default());
    let breaks: Vec<usize> = seg.segment_str(s).collect();
    write_offsets(breaks, out_ptr, out_len);
    0
}

#[no_mangle]
pub unsafe extern "C" fn cp_icu_segmenter_free_offsets(ptr: *mut usize, len: usize) {
    if !ptr.is_null() && len > 0 {
        let _ = Box::from_raw(slice::from_raw_parts_mut(ptr, len));
    }
}
