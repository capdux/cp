// Source: crates.io/rustybuzz@0.20.1 (https://github.com/harfbuzz/rustybuzz, MIT) | Class B Native Rust cdylib
// @cap/rustybuzz — Safe RAII CP wrapper over native Rust rustybuzz OpenType text shaping engine

const std = @import("std");
import {
    cp_rustybuzz_version,
    cp_rustybuzz_shape,
    cp_rustybuzz_measure,
    cp_rustybuzz_free,
} from "./_rustybuzz.cp";

pub err RustybuzzError {
    ShapeFailed,
    OutOfMemory,
}

pub struct ShapeMetrics {
    glyph_count: usize,
    total_x_advance: i32,
    units_per_em: u16,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_rustybuzz_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "rustybuzz";
}

/// Shape UTF-8 text with an OpenType/TrueType font, returning TSV lines:
/// `glyph_id\tcluster\tx_advance\ty_advance\tx_offset\ty_offset\n`
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn shapeTsv(
    alloc: std.mem.Allocator,
    font_data: []const u8,
    face_index: u32,
    text: []const u8,
): ([]u8)! {
    let out_tsv_ptr: ([*]u8)? = null;
    let out_tsv_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_rustybuzz_shape(
            font_data.ptr,
            font_data.len,
            face_index,
            text.ptr,
            text.len,
            &out_tsv_ptr,
            &out_tsv_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_rustybuzz_free(out_tsv_ptr, out_tsv_len);
            cp_rustybuzz_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[rustybuzz shapeTsv error] {s}\n", .{ep[0..out_err_len]});
        }
        return RustybuzzError.ShapeFailed;
    }

    if (tp := out_tsv_ptr) {
        return unsafe { alloc.dupe(u8, tp[0..out_tsv_len]) } catch return RustybuzzError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return RustybuzzError.OutOfMemory;
}

/// Shape UTF-8 text and return aggregate glyph metrics.
pub fn measure(
    font_data: []const u8,
    face_index: u32,
    text: []const u8,
): ShapeMetrics! {
    let glyph_count: usize = 0;
    let total_x_advance: i32 = 0;
    let units_per_em: u16 = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_rustybuzz_measure(
            font_data.ptr,
            font_data.len,
            face_index,
            text.ptr,
            text.len,
            &glyph_count,
            &total_x_advance,
            &units_per_em,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_rustybuzz_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[rustybuzz measure error] {s}\n", .{ep[0..out_err_len]});
        }
        return RustybuzzError.ShapeFailed;
    }

    return ShapeMetrics{
        .glyph_count = glyph_count,
        .total_x_advance = total_x_advance,
        .units_per_em = units_per_em,
    };
}
