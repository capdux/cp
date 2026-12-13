// arboard::clipboard_ext — HTML-to-text fallback, content classification & clipboard telemetry
const std = @import("std");

/// High-level content kind currently stored on a clipboard.
pub const ClipboardContentKind = enum {
    Empty,
    PlainText,
    Html,
    Image,
    FileList,

    pub fn label(): []const u8 {
        return switch (_) {
            .Empty => "empty",
            .PlainText => "text/plain",
            .Html => "text/html",
            .Image => "image/rgba",
            .FileList => "text/uri-list",
        };
    }
};

/// Convert simple HTML markup into a plain-text fallback (`alt_text` for `setHtml`).
pub fn htmlToPlainText(allocator: std.mem.Allocator, html: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let in_tag = false;
    let i: usize = 0;
    while (i < html.len) : (i += 1) {
        const c = html[i];
        if (c == '<') {
            in_tag = true;
            continue;
        }
        if (c == '>') {
            in_tag = false;
            continue;
        }
        if (in_tag) continue;

        if (c == '&') {
            if (std.mem.startsWith(u8, html[i..], "&amp;")) {
                try out.append(allocator, '&');
                i += 4;
            } else if (std.mem.startsWith(u8, html[i..], "&lt;")) {
                try out.append(allocator, '<');
                i += 3;
            } else if (std.mem.startsWith(u8, html[i..], "&gt;")) {
                try out.append(allocator, '>');
                i += 3;
            } else if (std.mem.startsWith(u8, html[i..], "&quot;")) {
                try out.append(allocator, '"');
                i += 5;
            } else if (std.mem.startsWith(u8, html[i..], "&nbsp;")) {
                try out.append(allocator, ' ');
                i += 5;
            } else {
                try out.append(allocator, c);
            }
        } else {
            try out.append(allocator, c);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Normalize CRLF (`\r\n`) and lone CR (`\r`) line endings to LF (`\n`).
pub fn normalizeLineEndingsToLf(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\r') {
            if (i + 1 < text.len and text[i + 1] == '\n') {
                continue;
            }
            try out.append(allocator, '\n');
        } else {
            try out.append(allocator, text[i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Telemetry counters for cross-platform clipboard operations.
pub struct ClipboardTelemetry {
    pub text_reads: u64 = 0,
    pub text_writes: u64 = 0,
    pub html_reads: u64 = 0,
    pub html_writes: u64 = 0,
    pub image_reads: u64 = 0,
    pub image_writes: u64 = 0,
    pub clears: u64 = 0,
    pub total_bytes_written: u64 = 0,

    pub static fn zero(): ClipboardTelemetry {
        return .{};
    }

    pub fn recordTextWrite(*_, len: usize) {
        _.text_writes += 1;
        _.total_bytes_written += @as(u64, len);
    }

    pub fn recordImageWrite(*_, len: usize) {
        _.image_writes += 1;
        _.total_bytes_written += @as(u64, len);
    }

    pub fn totalOps(): u64 {
        return _.text_reads + _.text_writes + _.html_reads + _.html_writes + _.image_reads + _.image_writes + _.clears;
    }

    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "ops={d} (text={d}/{d}, html={d}/{d}, img={d}/{d}, clears={d}, written={d}B)",
            .{
                _.totalOps(),
                _.text_reads,
                _.text_writes,
                _.html_reads,
                _.html_writes,
                _.image_reads,
                _.image_writes,
                _.clears,
                _.total_bytes_written,
            },
        );
    }
}
