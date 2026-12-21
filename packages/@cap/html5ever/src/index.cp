// Source: crates.io/html5ever@0.40.1 + markup5ever_rcdom@0.40.1 (https://github.com/servo/html5ever, MIT OR Apache-2.0) | Class B Native Rust cdylib
// @cap/html5ever — Safe RAII CP wrapper over native Rust Servo html5ever HTML5 parser & RcDom serializer

const std = @import("std");
import {
    cp_html5ever_version,
    cp_html5ever_parse_serialize,
    cp_html5ever_rewrite_index_html,
    cp_html5ever_extract_links,
    cp_html5ever_free_str,
} from "./_html5ever.cp";

pub err Html5everError {
    ParseFailed,
    RewriteFailed,
    OutOfMemory,
}

/// Returns the underlying Servo html5ever crate version string.
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_html5ever_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "html5ever";
}

/// Spec-compliant HTML5 parse + serialize round-trip using Servo's html5ever and RcDom.
/// Caller owns the returned UTF-8 HTML slice (`alloc.free(out)`).
pub fn parseAndSerialize(alloc: std.mem.Allocator, html: []const u8): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_html5ever_parse_serialize(
            html.ptr,
            html.len,
            &out_ptr,
            &out_len,
        );
    }
    defer {
        unsafe {
            cp_html5ever_free_str(out_ptr, out_len);
        }
    }

    if (rc != 0) {
        return Html5everError.ParseFailed;
    }

    if (p := out_ptr) {
        return unsafe { alloc.dupe(u8, p[0..out_len]) } catch return Html5everError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return Html5everError.OutOfMemory;
}

/// Parse `index.html` into an HTML5 RcDom, inject or update `<base href>`,
/// `<script type="importmap">`, `<link rel="stylesheet">`, and `<script type="module" src="...">`
/// (any empty parameter is skipped), and serialize back to valid HTML5.
/// Caller owns the returned UTF-8 HTML slice (`alloc.free(out)`).
pub fn rewriteIndexHtml(
    alloc: std.mem.Allocator,
    html: []const u8,
    base_href: []const u8,
    importmap_json: []const u8,
    css_href: []const u8,
    entry_script: []const u8,
): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_html5ever_rewrite_index_html(
            html.ptr,
            html.len,
            base_href.ptr,
            base_href.len,
            importmap_json.ptr,
            importmap_json.len,
            css_href.ptr,
            css_href.len,
            entry_script.ptr,
            entry_script.len,
            &out_ptr,
            &out_len,
        );
    }
    defer {
        unsafe {
            cp_html5ever_free_str(out_ptr, out_len);
        }
    }

    if (rc != 0) {
        return Html5everError.RewriteFailed;
    }

    if (p := out_ptr) {
        return unsafe { alloc.dupe(u8, p[0..out_len]) } catch return Html5everError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return Html5everError.OutOfMemory;
}

/// Parse HTML5 DOM and extract a JSON array of `<script src>`, `<link href>`, and `<img src>` attributes.
/// Each item has the shape `{"tag":"script|link|img","attr":"src|href","url":"..."}`.
/// Caller owns the returned UTF-8 JSON slice (`alloc.free(out)`).
pub fn extractAssetLinks(alloc: std.mem.Allocator, html: []const u8): ([]u8)! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_html5ever_extract_links(
            html.ptr,
            html.len,
            &out_ptr,
            &out_len,
        );
    }
    defer {
        unsafe {
            cp_html5ever_free_str(out_ptr, out_len);
        }
    }

    if (rc != 0) {
        return Html5everError.ParseFailed;
    }

    if (p := out_ptr) {
        return unsafe { alloc.dupe(u8, p[0..out_len]) } catch return Html5everError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "[]") } catch return Html5everError.OutOfMemory;
}
