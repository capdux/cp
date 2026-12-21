import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { eqAsciiIgnoreCase } from "./tlds.cp";
import { scanTokens } from "./scanner.cp";
import { parseMultiTokens, MultiToken, MultiTokenKind } from "./parser.cp";
import { LinkifyOptions, appendHtmlEscaped, renderAnchorTag, shouldLinkifyToken } from "./options.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const DEFAULT_IGNORED_HTML_TAGS: [6][]const u8 = [
    "a", "script", "style", "code", "pre", "textarea",
];

fn isIgnoredTag(tag_name: []const u8, extra_ignored: []const []const u8): bool {
    for (t of DEFAULT_IGNORED_HTML_TAGS) {
        if (eqAsciiIgnoreCase(t, tag_name)) return true;
    }
    for (t of extra_ignored) {
        if (eqAsciiIgnoreCase(t, tag_name)) return true;
    }
    return false;
}

/// Linkifies plain text into HTML (escaping HTML special characters and wrapping links in `<a>` tags).
pub fn linkifyStr(alloc: std.mem.Allocator, input: []const u8, opts: LinkifyOptions): ![]u8 {
    const raw_tokens = try scanTokens(alloc, input, opts.custom_schemes);
    defer { unsafe { alloc.free(raw_tokens); } }
    const multi = try parseMultiTokens(alloc, input, raw_tokens);
    defer { unsafe { alloc.free(multi); } }

    let out: std.ArrayList(u8) = .empty;
    for (tok of multi) {
        if (tok.kind == .nl) {
            if (opts.nl2br) {
                try out.appendSlice(alloc, "<br>\n");
            } else {
                try out.appendSlice(alloc, tok.value);
            }
            continue;
        }
        if (shouldLinkifyToken(tok, opts)) {
            try renderAnchorTag(alloc, &out, tok, opts);
        } else {
            try appendHtmlEscaped(alloc, &out, tok.value);
        }
    }
    return out.toOwnedSlice(alloc);
}

fn findTagEnd(html: []const u8, start: usize): usize {
    let i = start + 1;
    let in_quote: u8 = 0;
    while (i < html.len) : (i += 1) {
        const ch = html[i];
        if (in_quote != 0) {
            if (ch == in_quote) in_quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') {
            in_quote = ch;
            continue;
        }
        if (ch == '>') return i + 1;
    }
    return html.len;
}

fn extractTagName(tag_slice: []const u8): []const u8 {
    if (tag_slice.len < 2 || tag_slice[0] != '<') return "";
    let i: usize = 1;
    if (i < tag_slice.len && tag_slice[i] == '/') i += 1;
    while (i < tag_slice.len && isSpace(tag_slice[i])) : (i += 1) {}
    const start = i;
    while (i < tag_slice.len && (isAlpha(tag_slice[i]) || isDigit(tag_slice[i]) || tag_slice[i] == '-')) : (i += 1) {}
    return tag_slice[start..i];
}

fn isClosingTag(tag_slice: []const u8): bool {
    return tag_slice.len >= 2 && tag_slice[0] == '<' && tag_slice[1] == '/';
}

fn isSelfClosingTag(tag_slice: []const u8): bool {
    return tag_slice.len >= 3 && tag_slice[tag_slice.len - 2] == '/' && tag_slice[tag_slice.len - 1] == '>';
}

/// Linkifies text nodes inside an HTML string while preserving existing tags, attributes,
/// HTML comments, and skipping content inside `<a>`, `<script>`, `<style>`, `<code>`, `<pre>`.
pub fn linkifyHtml(alloc: std.mem.Allocator, html: []const u8, opts: LinkifyOptions, extra_ignored_tags: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let ignore_depth: usize = 0;
    let i: usize = 0;

    while (i < html.len) {
        if (html[i] == '<') {
            // HTML comment <!-- ... -->
            if (i + 4 <= html.len && std.mem.eql(u8, html[i .. i + 4], "<!--")) {
                if (end_idx := std.mem.indexOfPos(u8, html, i + 4, "-->")) {
                    try out.appendSlice(html[i .. end_idx + 3]);
                    i = end_idx + 3;
                } else {
                    try out.appendSlice(html[i..]);
                    i = html.len;
                }
                continue;
            }
            const tag_end = findTagEnd(html, i);
            const tag_slice = html[i..tag_end];
            const tag_name = extractTagName(tag_slice);
            if (tag_name.len > 0 && isIgnoredTag(tag_name, extra_ignored_tags)) {
                if (isClosingTag(tag_slice)) {
                    if (ignore_depth > 0) ignore_depth -= 1;
                } else if (!isSelfClosingTag(tag_slice)) {
                    ignore_depth += 1;
                }
            }
            try out.appendSlice(tag_slice);
            i = tag_end;
            continue;
        }

        // Plain text segment up to next '<'
        const text_start = i;
        while (i < html.len && html[i] != '<') : (i += 1) {}
        const text_seg = html[text_start..i];
        if (ignore_depth > 0) {
            try out.appendSlice(text_seg);
        } else {
            const linked = try linkifyStr(alloc, text_seg, opts);
            defer { unsafe { alloc.free(linked); } }
            try out.appendSlice(linked);
        }
    }

    return out.toOwnedSlice();
}
