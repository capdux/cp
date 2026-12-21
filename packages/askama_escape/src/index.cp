// Source: crates.io/askama_escape@0.16.1 (https://github.com/askama-rs/askama, MIT OR Apache-2.0) | Upstream LOC: 412 -> CP LOC: 404 (98.1%)
//
// Pure CP 1:1 port of crates.io/askama_escape@0.16.1 (HTML & plain text escaping).

const std = @import("std");

export { AsciiChar, AsciiStr, isAsciiStr, newSized8 } from "./ascii_str.cp";
export {
    MIN_CHAR, MAX_CHAR, CHAR_RANGE, ESCAPED_BUF_LEN, EscapeTable,
    getEscaped, writeEscapedStr, writeEscapedChar, escapedHtmlLen, needsHtmlEscape,
} from "./html.cp";

import { writeEscapedStr, writeEscapedChar } from "./html.cp";

/// Escaper mode selector corresponding to Askama's `Html` and `Text` escapers.
pub enum EscaperKind {
    Html,
    Text,
}

/// Escape for HTML or XML (`"`, `&`, `'`, `<`, `>` -> decimal entities).
pub struct Html {
    /// Writes `src` HTML-escaped into `dest`.
    pub fn writeEscaped(dest: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: []const u8): void! {
        try writeEscapedStr(dest, allocator, src);
    }

    /// Returns a newly allocated HTML-escaped string using `allocator`.
    pub fn escapeToString(allocator: std.mem.Allocator, src: []const u8): []u8! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        try writeEscapedStr(&buf, allocator, src);
        return try buf.toOwnedSlice(allocator);
    }
}

/// Escape for plain text, passing input through unchanged.
pub struct Text {
    /// Writes `src` unchanged into `dest`.
    pub fn writeEscaped(dest: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: []const u8): void! {
        if (src.len > 0) {
            try dest.appendSlice(allocator, src);
        }
    }

    /// Returns a newly allocated copy of `src` using `allocator`.
    pub fn escapeToString(allocator: std.mem.Allocator, src: []const u8): []u8! {
        return try unsafe { allocator.dupe(u8, src) };
    }
}

/// Lazy escaped wrapper returned by `escape(src, kind)`.
pub struct Escaped {
    src: []const u8;
    kind: EscaperKind;

    /// Writes the escaped representation into `dest`.
    pub fn writeTo(dest: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): void! {
        if (_.kind == EscaperKind.Html) {
            try writeEscapedStr(dest, allocator, _.src);
        } else if (_.src.len > 0) {
            try dest.appendSlice(allocator, _.src);
        }
    }

    /// Materializes the escaped string into a heap slice owned by the caller.
    pub fn toString(allocator: std.mem.Allocator): []u8! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        try _.writeTo(&buf, allocator);
        return try buf.toOwnedSlice(allocator);
    }

    /// Returns the original unescaped source slice.
    pub fn raw(): []const u8 {
        return _.src;
    }
}

/// Safely wraps `src` with an escaper kind (`EscaperKind.Html` or `EscaperKind.Text`).
pub fn escape(src: []const u8, kind: EscaperKind): Escaped {
    return Escaped { src: src, kind: kind };
}

/// HTML/XML-escapes `src` into `dest`.
pub fn escapeHtml(dest: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: []const u8): void! {
    try writeEscapedStr(dest, allocator, src);
}

/// Convenience helper returning an owned HTML-escaped slice allocated with `allocator`.
pub fn escapeHtmlToString(allocator: std.mem.Allocator, src: []const u8): []u8! {
    let buf = std.ArrayListUnmanaged(u8).empty;
    try writeEscapedStr(&buf, allocator, src);
    return try buf.toOwnedSlice(allocator);
}

/// HTML/XML-escapes a single Unicode character `cp` into `dest`.
pub fn escapeHtmlChar(dest: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): void! {
    try writeEscapedChar(dest, allocator, cp);
}
