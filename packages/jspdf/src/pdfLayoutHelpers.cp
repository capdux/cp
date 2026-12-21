// Pure CP layout helpers for JsPDF: page boxes/margins, aspect-ratio fitting, headers/footers, badges, and Code39 vector barcodes.
const std = @import("std");
import {
    Color,
    PaintStyle,
    Rect2D,
    TextAlign,
    TextOptions,
    JsPdfError,
} from "./types.cp";
import { JsPDF } from "./pdfCore.cp";

/// Page margin specification in user units.
pub struct Margins {
    top: f64 = 15.0,
    right: f64 = 15.0,
    bottom: f64 = 15.0,
    left: f64 = 15.0,

    pub static fn uniform(m: f64): Margins {
        return .{ .top = m, .right = m, .bottom = m, .left = m };
    }

    pub static fn symmetric(vertical: f64, horizontal: f64): Margins {
        return .{ .top = vertical, .right = horizontal, .bottom = vertical, .left = horizontal };
    }
}

/// Compute the inner printable content rectangle for the active page of `doc`.
pub fn computeContentBox(doc: *JsPDF, margins: Margins): Rect2D {
    const pw = doc.getPageWidth();
    const ph = doc.getPageHeight();
    return .{
        .x = margins.left,
        .y = margins.top,
        .w = @max(pw - margins.left - margins.right, 0.0),
        .h = @max(ph - margins.top - margins.bottom, 0.0),
    };
}

/// Fit an item of size `(src_w, src_h)` inside `bounds` while preserving aspect ratio (contain).
pub fn fitRectContain(src_w: f64, src_h: f64, bounds: Rect2D): Rect2D {
    if (src_w <= 0.0 or src_h <= 0.0 or bounds.w <= 0.0 or bounds.h <= 0.0) {
        return .{ .x = bounds.x, .y = bounds.y, .w = 0.0, .h = 0.0 };
    }
    const scale = @min(bounds.w / src_w, bounds.h / src_h);
    const w = src_w * scale;
    const h = src_h * scale;
    return .{
        .x = bounds.x + (bounds.w - w) / 2.0,
        .y = bounds.y + (bounds.h - h) / 2.0,
        .w = w,
        .h = h,
    };
}

/// Center a rectangle of size `(w, h)` inside `container`.
pub fn centerRect(w: f64, h: f64, container: Rect2D): Rect2D {
    return .{
        .x = container.x + (container.w - w) / 2.0,
        .y = container.y + (container.h - h) / 2.0,
        .w = w,
        .h = h,
    };
}

/// Stamp a running header across every page of `doc`, replacing `{page}` and `{pages}` placeholders.
pub fn applyRunningHeader(
    doc: *JsPDF,
    template: []const u8,
    y: f64,
    font_size: f64,
    align: TextAlign,
    color: Color,
): !void {
    const total = doc.getNumberOfPages();
    const saved_page = doc.getCurrentPageNumber();
    const saved_size = doc.getFontSize();
    defer {
        doc.setFontSize(saved_size);
        if (saved_page >= 1 and saved_page <= total) {
            doc.setPage(saved_page) catch {};
        }
    }

    const total_str = try std.fmt.allocPrint(doc.alloc, "{d}", .{total});
    defer { unsafe { doc.alloc.free(total_str); } }

    let p: usize = 1;
    while (p <= total) {
        try doc.setPage(p);
        doc.setFontSize(font_size);
        doc.setTextColor(color);

        const page_str = try std.fmt.allocPrint(doc.alloc, "{d}", .{p});
        defer { unsafe { doc.alloc.free(page_str); } }

        const step1 = try std.mem.replaceOwned(u8, doc.alloc, template, "{page}", page_str);
        defer { unsafe { doc.alloc.free(step1); } }
        const final_txt = try std.mem.replaceOwned(u8, doc.alloc, step1, "{pages}", total_str);
        defer { unsafe { doc.alloc.free(final_txt); } }

        const pw = doc.getPageWidth();
        const tx: f64 = switch (align) {
            .Left => 15.0,
            .Center => pw / 2.0,
            .Right => pw - 15.0,
            .Justify => 15.0,
        };
        let opts = TextOptions{};
        opts.align = align;
        try doc.text(final_txt, tx, y, opts);
        p += 1;
    }
}

/// Stamp a running footer across every page of `doc`, replacing `{page}` and `{pages}` placeholders.
pub fn applyRunningFooter(
    doc: *JsPDF,
    template: []const u8,
    bottom_offset: f64,
    font_size: f64,
    align: TextAlign,
    color: Color,
): !void {
    const total = doc.getNumberOfPages();
    const saved_page = doc.getCurrentPageNumber();
    const saved_size = doc.getFontSize();
    defer {
        doc.setFontSize(saved_size);
        if (saved_page >= 1 and saved_page <= total) {
            doc.setPage(saved_page) catch {};
        }
    }

    const total_str = try std.fmt.allocPrint(doc.alloc, "{d}", .{total});
    defer { unsafe { doc.alloc.free(total_str); } }

    let p: usize = 1;
    while (p <= total) {
        try doc.setPage(p);
        doc.setFontSize(font_size);
        doc.setTextColor(color);

        const page_str = try std.fmt.allocPrint(doc.alloc, "{d}", .{p});
        defer { unsafe { doc.alloc.free(page_str); } }

        const step1 = try std.mem.replaceOwned(u8, doc.alloc, template, "{page}", page_str);
        defer { unsafe { doc.alloc.free(step1); } }
        const final_txt = try std.mem.replaceOwned(u8, doc.alloc, step1, "{pages}", total_str);
        defer { unsafe { doc.alloc.free(final_txt); } }

        const pw = doc.getPageWidth();
        const ph = doc.getPageHeight();
        const tx: f64 = switch (align) {
            .Left => 15.0,
            .Center => pw / 2.0,
            .Right => pw - 15.0,
            .Justify => 15.0,
        };
        let opts = TextOptions{};
        opts.align = align;
        try doc.text(final_txt, tx, ph - bottom_offset, opts);
        p += 1;
    }
}

/// Draw a rounded pill badge with centered label.
pub fn drawBadge(
    doc: *JsPDF,
    x: f64,
    y: f64,
    label: []const u8,
    bg_color: Color,
    fg_color: Color,
    pad_x: f64,
    pad_y: f64,
): !Rect2D {
    const tw = doc.getTextWidth(label);
    const th = doc.getLineHeight() / doc.scale_factor;
    const w = tw + pad_x * 2.0;
    const h = th + pad_y * 2.0;
    const r = h / 2.0;

    try doc.saveGraphicsState();
    try doc.setFillColor(bg_color);
    try doc.roundedRect(x, y, w, h, r, r, PaintStyle.Fill);
    doc.setTextColor(fg_color);
    let opts = TextOptions{};
    opts.align = TextAlign.Center;
    opts.baseline = .Middle;
    try doc.text(label, x + w / 2.0, y + h / 2.0, opts);
    try doc.restoreGraphicsState();
    return .{ .x = x, .y = y, .w = w, .h = h };
}

/// Draw a horizontal progress bar at `(x, y, w, h)` for `ratio` in `[0.0, 1.0]`.
pub fn drawProgressBar(
    doc: *JsPDF,
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    ratio_in: f64,
    track_color: Color,
    fill_color: Color,
): !void {
    const ratio = if (ratio_in < 0.0) 0.0 else if (ratio_in > 1.0) 1.0 else ratio_in;
    const r = @min(h / 2.0, w / 2.0);
    try doc.saveGraphicsState();
    try doc.setFillColor(track_color);
    try doc.roundedRect(x, y, w, h, r, r, PaintStyle.Fill);
    const fill_w = w * ratio;
    if (fill_w > 0.1) {
        try doc.setFillColor(fill_color);
        try doc.roundedRect(x, y, fill_w, h, @min(r, fill_w / 2.0), r, PaintStyle.Fill);
    }
    try doc.restoreGraphicsState();
}

/// Code 39 1D barcode encoding entry (9 bars/spaces: 'w' = wide 3x, 'n' = narrow 1x).
pub struct Code39Entry {
    ch: u8,
    pattern: *const [9]u8,
}

pub const CODE39_TABLE: []const Code39Entry = &.{
    .{ .ch = '0', .pattern = "nnnwwnwnn" },
    .{ .ch = '1', .pattern = "wnnwnnnnw" },
    .{ .ch = '2', .pattern = "nnwwnnnnw" },
    .{ .ch = '3', .pattern = "wnwwnnnnn" },
    .{ .ch = '4', .pattern = "nnnwwnnnw" },
    .{ .ch = '5', .pattern = "wnnwwnnnn" },
    .{ .ch = '6', .pattern = "nnwwwnnnn" },
    .{ .ch = '7', .pattern = "nnnwnnwnw" },
    .{ .ch = '8', .pattern = "wnnwnnwnn" },
    .{ .ch = '9', .pattern = "nnwwnnwnn" },
    .{ .ch = 'A', .pattern = "wnnnnwnnw" },
    .{ .ch = 'B', .pattern = "nnwnnwnnw" },
    .{ .ch = 'C', .pattern = "wnwnnwnnn" },
    .{ .ch = 'D', .pattern = "nnnnwwnnw" },
    .{ .ch = 'E', .pattern = "wnnnwwnnn" },
    .{ .ch = 'F', .pattern = "nnwnwwnnn" },
    .{ .ch = 'G', .pattern = "nnnnnwwnw" },
    .{ .ch = 'H', .pattern = "wnnnnwwnn" },
    .{ .ch = 'I', .pattern = "nnwnnwwnn" },
    .{ .ch = 'J', .pattern = "nnnnwwwnn" },
    .{ .ch = 'K', .pattern = "wnnnnnnww" },
    .{ .ch = 'L', .pattern = "nnwnnnnww" },
    .{ .ch = 'M', .pattern = "wnwnnnnwn" },
    .{ .ch = 'N', .pattern = "nnnnwnnww" },
    .{ .ch = 'O', .pattern = "wnnnwnnwn" },
    .{ .ch = 'P', .pattern = "nnwnwnnwn" },
    .{ .ch = 'Q', .pattern = "nnnnnnwww" },
    .{ .ch = 'R', .pattern = "wnnnnnwwn" },
    .{ .ch = 'S', .pattern = "nnwnnnwwn" },
    .{ .ch = 'T', .pattern = "nnnnwnwwn" },
    .{ .ch = 'U', .pattern = "wwnnnnnnw" },
    .{ .ch = 'V', .pattern = "nwwnnnnnw" },
    .{ .ch = 'W', .pattern = "wwwnnnnnn" },
    .{ .ch = 'X', .pattern = "nwnnwnnnw" },
    .{ .ch = 'Y', .pattern = "wwnnwnnnn" },
    .{ .ch = 'Z', .pattern = "nwwnwnnnn" },
    .{ .ch = '-', .pattern = "nwnnnnwnw" },
    .{ .ch = '.', .pattern = "wwnnnnwnn" },
    .{ .ch = ' ', .pattern = "nwwnnnwnn" },
    .{ .ch = '*', .pattern = "nwnnwnwnn" },
};

fn lookupCode39Pattern(ch: u8): (*const [9]u8)? {
    const upper = std.ascii.toUpper(ch);
    for (entry of CODE39_TABLE) {
        if (entry.ch == upper) return entry.pattern;
    }
    return null;
}

/// Render a vector Code 39 barcode at `(x, y)` with narrow bar width `module_w` and bar height `height`.
/// Returns the total rendered width in user units.
pub fn drawCode39Barcode(
    doc: *JsPDF,
    value: []const u8,
    x: f64,
    y: f64,
    module_w: f64,
    height: f64,
): !f64 {
    if (module_w <= 0.0 or height <= 0.0) return JsPdfError.InvalidArgument;
    try doc.saveGraphicsState();
    try doc.setFillColor(Color.black());

    let cur_x = x;
    const star = lookupCode39Pattern('*').?;
    cur_x = try emitCode39Char(doc, star, cur_x, y, module_w, height);
    cur_x += module_w;

    for (ch of value) {
        if (pat := lookupCode39Pattern(ch)) {
            cur_x = try emitCode39Char(doc, pat, cur_x, y, module_w, height);
            cur_x += module_w;
        }
    }
    cur_x = try emitCode39Char(doc, star, cur_x, y, module_w, height);
    try doc.restoreGraphicsState();
    return cur_x - x;
}

fn emitCode39Char(
    doc: *JsPDF,
    pattern: *const [9]u8,
    start_x: f64,
    y: f64,
    module_w: f64,
    height: f64,
): !f64 {
    let cur_x = start_x;
    let i: usize = 0;
    while (i < 9) {
        const w = if (pattern[i] == 'w') module_w * 3.0 else module_w;
        if ((i % 2) == 0) {
            try doc.rect(cur_x, y, w, height, PaintStyle.Fill);
        }
        cur_x += w;
        i += 1;
    }
    return cur_x;
}
