// Source: crates.io/icu_segmenter@2.4.0 (https://github.com/unicode-org/icu4x, Unicode-3.0) | Class B Native Rust cdylib
const std = @import("std");
import {
    cp_icu_segmenter_version,
    cp_icu_segmenter_grapheme_breaks,
    cp_icu_segmenter_word_breaks,
    cp_icu_segmenter_sentence_breaks,
    cp_icu_segmenter_line_breaks,
    cp_icu_segmenter_free_offsets,
} from "./_icu_segmenter.cp";

pub err IcuSegmenterError {
    InvalidUtf8,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_icu_segmenter_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "icu_segmenter";
}

pub fn graphemeBreaks(alloc: std.mem.Allocator, text: []const u8): ![]usize {
    let out_ptr: ([*]usize)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_segmenter_grapheme_breaks(text.ptr, text.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuSegmenterError.InvalidUtf8;
    if (p := out_ptr) {
        defer unsafe { cp_icu_segmenter_free_offsets(p, out_len); }
        return try unsafe { alloc.dupe(usize, p[0..out_len]) };
    }
    return try unsafe { alloc.alloc(usize, 0) };
}

pub fn wordBreaks(alloc: std.mem.Allocator, text: []const u8): ![]usize {
    let out_ptr: ([*]usize)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_segmenter_word_breaks(text.ptr, text.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuSegmenterError.InvalidUtf8;
    if (p := out_ptr) {
        defer unsafe { cp_icu_segmenter_free_offsets(p, out_len); }
        return try unsafe { alloc.dupe(usize, p[0..out_len]) };
    }
    return try unsafe { alloc.alloc(usize, 0) };
}

pub fn sentenceBreaks(alloc: std.mem.Allocator, text: []const u8): ![]usize {
    let out_ptr: ([*]usize)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_segmenter_sentence_breaks(text.ptr, text.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuSegmenterError.InvalidUtf8;
    if (p := out_ptr) {
        defer unsafe { cp_icu_segmenter_free_offsets(p, out_len); }
        return try unsafe { alloc.dupe(usize, p[0..out_len]) };
    }
    return try unsafe { alloc.alloc(usize, 0) };
}

pub fn lineBreaks(alloc: std.mem.Allocator, text: []const u8): ![]usize {
    let out_ptr: ([*]usize)? = null;
    let out_len: usize = 0;
    let rc = unsafe { cp_icu_segmenter_line_breaks(text.ptr, text.len, &out_ptr, &out_len) };
    if (rc != 0) return IcuSegmenterError.InvalidUtf8;
    if (p := out_ptr) {
        defer unsafe { cp_icu_segmenter_free_offsets(p, out_len); }
        return try unsafe { alloc.dupe(usize, p[0..out_len]) };
    }
    return try unsafe { alloc.alloc(usize, 0) };
}
