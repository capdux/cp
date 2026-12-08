// HTML-to-Markdown serializer configuration, context, and text/line utilities.
// Mirrors crates.io/dom_query serializing/md/{constants,ctx,heading,lines,text_utils}.rs.
const std = @import("std");
import { isHtmlWhitespace, trimHtmlWhitespace } from "./entities.cp";

pub enum HeadingStyle: u8 {
    Atx,
    Setext,
}

pub enum BulletMarker: u8 {
    Dash,
    Asterisk,
    Plus,

    pub fn char(): u8 {
        return switch (_) {
            BulletMarker.Dash => '-',
            BulletMarker.Asterisk => '*',
            BulletMarker.Plus => '+',
        };
    }
}

pub enum CodeBlockStyle: u8 {
    Fenced,
    Indented,
}

const DEFAULT_SKIP_TAGS: [5][]const u8 = [ "script", "style", "noscript", "template", "head" ];

/// Configuration for HTML-to-Markdown conversion.
pub struct MdConfig {
    heading_style: HeadingStyle,
    bullet_marker: BulletMarker,
    code_block_style: CodeBlockStyle,
    hr_str: []const u8,
    strong_delimiter: []const u8,
    em_delimiter: []const u8,
    include_tables: bool,
    escape_misc: bool,
    skip_tags: []const []const u8,

    pub static fn defaultConfig(): MdConfig {
        return MdConfig {
            heading_style: HeadingStyle.Atx,
            bullet_marker: BulletMarker.Dash,
            code_block_style: CodeBlockStyle.Fenced,
            hr_str: "---",
            strong_delimiter: "**",
            em_delimiter: "*",
            include_tables: true,
            escape_misc: true,
            skip_tags: &DEFAULT_SKIP_TAGS,
        };
    }

    pub fn shouldSkipTag(tag: []const u8): bool {
        for (st of _.skip_tags) {
            if (std.ascii.eqlIgnoreCase(st, tag)) return true;
        }
        return false;
    }
}

/// Compute minimum backtick fence length greater than any backtick run in `code`.
pub fn computeBacktickFenceLen(code: []const u8, min_len: usize): usize {
    let max_run: usize = 0;
    let cur_run: usize = 0;
    for (c of code) {
        if (c == '`') {
            cur_run += 1;
            if (cur_run > max_run) max_run = cur_run;
        } else {
            cur_run = 0;
        }
    }
    const needed = max_run + 1;
    return if (needed > min_len) needed else min_len;
}

/// Collapse runs of HTML whitespace into a single ASCII space.
pub fn collapseInlineWhitespace(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let prev_ws = false;
    for (c of text) {
        if (isHtmlWhitespace(c)) {
            if (!prev_ws) {
                try out.append(alloc, ' ');
                prev_ws = true;
            }
        } else {
            try out.append(alloc, c);
            prev_ws = false;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Escape Markdown special inline characters in plain text.
pub fn escapeMdText(alloc: std.mem.Allocator, text: []const u8, escape_misc: bool): ![]u8 {
    if (!escape_misc) return try alloc.dupe(u8, text);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of text) {
        switch (c) {
            '\\', '`', '*', '_', '[', ']' => {
                try out.append(alloc, '\\');
                try out.append(alloc, c);
            },
            else => try out.append(alloc, c),
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Escape parentheses/spaces in Markdown link destinations.
pub fn formatMdUrl(alloc: std.mem.Allocator, url: []const u8): ![]u8 {
    const trimmed = trimHtmlWhitespace(url);
    let needs_angles = false;
    for (c of trimmed) {
        if (c == ' ' || c == '(' || c == ')' || c == '\t' || c == '\n') {
            needs_angles = true;
            break;
        }
    }
    if (needs_angles) {
        return try std.fmt.allocPrint(alloc, "<{s}>", .{trimmed});
    }
    return try alloc.dupe(u8, trimmed);
}

/// Prefix every line in `text` with `prefix` (used for blockquotes `> ` and list continuations).
pub fn prefixLines(alloc: std.mem.Allocator, text: []const u8, prefix: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) {
        if (i == text.len || text[i] == '\n') {
            const line = text[start..i];
            if (line.len == 0 && std.mem.eql(u8, prefix, "> ")) {
                try out.append(alloc, '>');
            } else {
                try out.appendSlice(alloc, prefix);
                try out.appendSlice(alloc, line);
            }
            if (i < text.len) try out.append(alloc, '\n');
            start = i + 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Normalize blank lines in final Markdown output (at most 2 consecutive newlines, trimmed ends).
pub fn normalizeMdOutput(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const trimmed = trimHtmlWhitespace(raw);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let nl_count: usize = 0;
    for (c of trimmed) {
        if (c == '\r') continue;
        if (c == '\n') {
            // Trim trailing spaces before newline
            while (out.items.len > 0 && (out.items[out.items.len - 1] == ' ' || out.items[out.items.len - 1] == '\t')) {
                * = out.pop();
            }
            nl_count += 1;
            if (nl_count <= 2) try out.append(alloc, '\n');
        } else {
            nl_count = 0;
            try out.append(alloc, c);
        }
    }
    while (out.items.len > 0 && isHtmlWhitespace(out.items[out.items.len - 1])) {
        * = out.pop();
    }
    return try out.toOwnedSlice(alloc);
}

/// Extract language identifier from a `class` attribute (e.g. `language-rust` or `lang-js`).
pub fn extractCodeLanguage(class_attr: ([]const u8)?): ([]const u8)? {
    const cls = class_attr orelse return null;
    let i: usize = 0;
    while (i < cls.len) {
        while (i < cls.len && isHtmlWhitespace(cls[i])) i += 1;
        const start = i;
        while (i < cls.len && !isHtmlWhitespace(cls[i])) i += 1;
        if (i > start) {
            const tok = cls[start..i];
            if (std.mem.startsWith(u8, tok, "language-") && tok.len > 9) return tok[9..];
            if (std.mem.startsWith(u8, tok, "lang-") && tok.len > 5) return tok[5..];
        }
    }
    return null;
}

/// Parse HTML heading level `1..=6` from tag name `h1`..`h6`.
pub fn headingLevel(tag: []const u8): u8? {
    if (tag.len == 2 && (tag[0] == 'h' || tag[0] == 'H') && tag[1] >= '1' && tag[1] <= '6') {
        return tag[1] - '0';
    }
    return null;
}
