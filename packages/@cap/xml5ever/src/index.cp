// Source: crates.io/xml5ever@0.40.0 (https://github.com/servo/html5ever, MIT OR Apache-2.0) | Class B Native Rust cdylib
// @cap/xml5ever — Safe RAII CP wrapper over native Rust Servo xml5ever XML5 parser

const std = @import("std");
import {
    cp_xml5ever_version,
    cp_xml5ever_tokenize,
    cp_xml5ever_extract_text,
    cp_xml5ever_free,
} from "./_xml5ever.cp";

pub err Xml5everError {
    ParseFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_xml5ever_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "xml5ever";
}

/// Tokenize XML5 input using Servo's xml5ever, returning newline-delimited token events.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn tokenize(alloc: std.mem.Allocator, xml: []const u8): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_xml5ever_tokenize(
            xml.ptr,
            xml.len,
            &out_ptr,
            &out_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_xml5ever_free(out_ptr, out_len);
            cp_xml5ever_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[xml5ever tokenize error] {s}\n", .{ep[0..out_err_len]});
        }
        return Xml5everError.ParseFailed;
    }

    if (tp := out_ptr) {
        return unsafe { alloc.dupe(u8, tp[0..out_len]) } catch return Xml5everError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return Xml5everError.OutOfMemory;
}

/// Extract concatenated text content from an XML5 document.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn extractText(alloc: std.mem.Allocator, xml: []const u8): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_xml5ever_extract_text(
            xml.ptr,
            xml.len,
            &out_ptr,
            &out_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_xml5ever_free(out_ptr, out_len);
            cp_xml5ever_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[xml5ever extractText error] {s}\n", .{ep[0..out_err_len]});
        }
        return Xml5everError.ParseFailed;
    }

    if (tp := out_ptr) {
        return unsafe { alloc.dupe(u8, tp[0..out_len]) } catch return Xml5everError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return Xml5everError.OutOfMemory;
}
