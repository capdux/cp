// Source: crates.io/syntect@5.3.0 (https://github.com/trishume/syntect, MIT) | Class B Native Rust cdylib
// @cap/syntect — Safe RAII CP wrapper over native Rust syntect TextMate syntax highlighter

const std = @import("std");
import {
    cp_syntect_version,
    cp_syntect_highlight_html,
    cp_syntect_list_themes,
    cp_syntect_free,
} from "./_syntect.cp";

pub err SyntectError {
    HighlightFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_syntect_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "syntect";
}

/// Highlight source code to HTML using syntect's built-in Sublime Text grammars & themes.
/// `ext`: language file extension (e.g. "rs", "js", "py", "json") or syntax name.
/// `theme`: theme name (e.g. "base16-ocean.dark", "InspiredGitHub", or "" for default).
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn highlightHtml(
    alloc: std.mem.Allocator,
    code: []const u8,
    ext: []const u8,
    theme: []const u8,
): ([]u8)! {
    let out_html_ptr: ([*]u8)? = null;
    let out_html_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_syntect_highlight_html(
            code.ptr,
            code.len,
            ext.ptr,
            ext.len,
            theme.ptr,
            theme.len,
            &out_html_ptr,
            &out_html_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_syntect_free(out_html_ptr, out_html_len);
            cp_syntect_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[syntect highlightHtml error] {s}\n", .{ep[0..out_err_len]});
        }
        return SyntectError.HighlightFailed;
    }

    if (hp := out_html_ptr) {
        return unsafe { alloc.dupe(u8, hp[0..out_html_len]) } catch return SyntectError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SyntectError.OutOfMemory;
}

/// Return newline-separated list of built-in syntect theme names.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn listThemes(alloc: std.mem.Allocator): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;

    unsafe {
        * = cp_syntect_list_themes(&out_ptr, &out_len);
    }
    defer {
        unsafe {
            cp_syntect_free(out_ptr, out_len);
        }
    }

    if (tp := out_ptr) {
        return unsafe { alloc.dupe(u8, tp[0..out_len]) } catch return SyntectError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return SyntectError.OutOfMemory;
}
