// arboard::html_sanitizer — HTML fragment wrapping, entity escaping, and plain-text-to-HTML conversion
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Escape plain text for safe embedding inside HTML (`&`, `<`, `>`, `"`, `'`).
pub fn escapeHtmlEntities(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of text) {
        switch (c) {
            '&' => try out.appendSlice(allocator, "&amp;"),
            '<' => try out.appendSlice(allocator, "&lt;"),
            '>' => try out.appendSlice(allocator, "&gt;"),
            '"' => try out.appendSlice(allocator, "&quot;"),
            '\'' => try out.appendSlice(allocator, "&#39;"),
            else => try out.append(allocator, c),
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Convert plain text (preserving line breaks as `<br>`) into a clean HTML clipboard fragment.
pub fn plainTextToHtmlFragment(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "<span>");
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '\r') {
            continue;
        } else if (c == '\n') {
            try out.appendSlice(allocator, "<br>");
        } else if (c == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else if (c == '"') {
            try out.appendSlice(allocator, "&quot;");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.appendSlice(allocator, "</span>");
    return try out.toOwnedSlice(allocator);
}

/// Wrap an HTML fragment in a UTF-8 HTML document envelope with `<!--StartFragment-->` markers.
pub fn wrapHtmlDocument(allocator: std.mem.Allocator, fragment: []const u8): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body><!--StartFragment-->{s}<!--EndFragment--></body></html>",
        .{fragment},
    );
}

/// Extract the inner fragment between `<!--StartFragment-->` and `<!--EndFragment-->` markers if present.
pub fn extractHtmlFragment(html: []const u8): []const u8 {
    const start_marker = "<!--StartFragment-->";
    const end_marker = "<!--EndFragment-->";
    const s_idx = std.mem.indexOf(u8, html, start_marker) orelse return html;
    const after_start = s_idx + start_marker.len;
    const e_idx = std.mem.indexOfPos(u8, html, after_start, end_marker) orelse return html[after_start..];
    return html[after_start..e_idx];
}

/// Strip `<script>...</script>` and `<style>...</style>` blocks from untrusted clipboard HTML.
pub fn stripScriptAndStyleBlocks(allocator: std.mem.Allocator, html: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < html.len) {
        if (html[i] == '<') {
            if (i + 7 <= html.len and std.ascii.eqlIgnoreCase(html[i .. i + 7], "<script")) {
                if (end_pos := findTagEndIgnoreCase(html, i + 7, "</script>")) {
                    i = end_pos;
                    continue;
                }
            }
            if (i + 6 <= html.len and std.ascii.eqlIgnoreCase(html[i .. i + 6], "<style")) {
                if (end_pos := findTagEndIgnoreCase(html, i + 6, "</style>")) {
                    i = end_pos;
                    continue;
                }
            }
        }
        try out.appendByte(html[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn findTagEndIgnoreCase(haystack: []const u8, start: usize, needle: []const u8): usize? {
    if (needle.len == 0 or start + needle.len > haystack.len) return null;
    let i = start;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return i + needle.len;
        }
    }
    return null;
}

/// Check whether a string looks like an HTML snippet (contains `<` and `>`).
pub fn looksLikeHtml(s: []const u8): bool {
    const lt = std.mem.indexOfScalar(u8, s, '<') orelse return false;
    return std.mem.indexOfScalarPos(u8, s, lt + 1, '>') != null;
}

/// Format an anchor `<a href="...">label</a>` clipboard HTML snippet with escaped attributes.
pub fn buildHtmlLinkSnippet(allocator: std.mem.Allocator, href: []const u8, label: []const u8): ![]u8 {
    const esc_href = try escapeHtmlEntities(allocator, href);
    defer { unsafe { allocator.free(esc_href); } }
    const esc_label = try escapeHtmlEntities(allocator, label);
    defer { unsafe { allocator.free(esc_label); } }
    return try std.fmt.allocPrint(allocator, "<a href=\"{s}\">{s}</a>", .{ esc_href, esc_label });
}

/// Count the number of UTF-8 codepoints in a clipboard string (or `null` if invalid UTF-8).
pub fn countUtf8Codepoints(text: []const u8): usize? {
    const view = std.unicode.Utf8View.init(text) catch return null;
    let it = view.iterator();
    let count: usize = 0;
    while (it.nextCodepoint() != null) : (count += 1) {}
    return count;
}

/// Truncate a UTF-8 clipboard string cleanly on a codepoint boundary to at most `max_bytes`.
pub fn truncateUtf8Bytes(text: []const u8, max_bytes: usize): []const u8 {
    if (text.len <= max_bytes) return text;
    let cut = max_bytes;
    while (cut > 0 and (text[cut] & 0xC0) == 0x80) : (cut -= 1) {}
    return text[0..cut];
}

/// Build a Markdown-style fenced code block from clipboard text and optional language tag.
pub fn wrapAsMarkdownCodeBlock(allocator: std.mem.Allocator, lang: []const u8, code: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "```{s}\n{s}\n```\n", .{ lang, code });
}

/// Strip leading UTF-8 BOM (`0xEF 0xBB 0xBF`) if present in clipboard text from Windows apps.
pub fn stripUtf8Bom(text: []const u8): []const u8 {
    if (text.len >= 3 and text[0] == 0xEF and text[1] == 0xBB and text[2] == 0xBF) {
        return text[3..];
    }
    return text;
}

/// Compute a compact single-line summary of clipboard text (byte length, line count, BOM presence).
pub struct TextSummary {
    pub byte_len: usize,
    pub line_count: usize,
    pub has_bom: bool,
    pub has_crlf: bool,

    pub static fn analyze(raw: []const u8): TextSummary {
        const has_bom = raw.len >= 3 and raw[0] == 0xEF and raw[1] == 0xBB and raw[2] == 0xBF;
        let lines: usize = if (raw.len == 0) 0 else 1;
        let has_crlf = false;
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] == '\n') {
                lines += 1;
                if (i > 0 and raw[i - 1] == '\r') has_crlf = true;
            }
        }
        return .{
            .byte_len = raw.len,
            .line_count = lines,
            .has_bom = has_bom,
            .has_crlf = has_crlf,
        };
    }
}

/// Check whether a clipboard text buffer contains only printable ASCII + standard whitespace.
pub fn isPrintableAsciiText(text: []const u8): bool {
    for (b of text) {
        const ok = (b >= 0x20 and b <= 0x7E) or b == '\n' or b == '\r' or b == '\t';
        if (!ok) return false;
    }
    return true;
}

/// Count non-empty (non-whitespace) lines in a clipboard text buffer.
pub fn countNonEmptyLines(text: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        if (std.mem.trim(u8, line, " \t\r").len > 0) count += 1;
    }
    return count;
}
