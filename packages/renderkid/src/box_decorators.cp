// Block decorators, margin collapsing, alignment, and background-fill helpers for renderkid@3.0.0
// (port of lib/layout/block/{blockAppendor,blockPrependor,lineAppendor,linePrependor,lineWrapper})
const std = @import("std");
import { strEq } from "cap:ascii";
import { SpecialString } from "./special_string.cp";
import { BulletAlign } from "./declarations.cp";

pub enum HorizontalAlign {
    Left,
    Right,
    Center,
}

/// Tracks vertical margin collapsing between adjacent sibling blocks.
pub struct MarginCollapser {
    pending_bottom: usize = 0,
    has_emitted_content: bool = false,

    pub fn recordBlockEnd(*_, margin_bottom: usize) {
        if (margin_bottom > _.pending_bottom) {
            _.pending_bottom = margin_bottom;
        }
        _.has_emitted_content = true;
    }

    /// Compute the collapsed vertical gap when a new block with `margin_top` begins.
    pub fn consumeGap(*_, margin_top: usize): usize {
        const gap = if (margin_top > _.pending_bottom) margin_top else _.pending_bottom;
        _.pending_bottom = 0;
        return gap;
    }

    pub fn reset(*_) {
        _.pending_bottom = 0;
        _.has_emitted_content = false;
    }
}

/// Align a tag-aware `SpecialString` line within `target_width` columns using left/right/center padding.
pub fn alignLine(
    alloc: std.mem.Allocator,
    line_markup: []const u8,
    target_width: usize,
    alignment: HorizontalAlign,
): ![]u8 {
    let ss = try SpecialString.init(alloc, line_markup);
    defer ss.deinit(alloc);
    const vis_len = ss.visibleLength();
    if (vis_len >= target_width) {
        return alloc.dupe(u8, line_markup);
    }

    const total_pad = target_width - vis_len;
    let pad_left: usize = 0;
    let pad_right: usize = 0;
    switch (alignment) {
        .Left => { pad_right = total_pad; },
        .Right => { pad_left = total_pad; },
        .Center => {
            pad_left = total_pad / 2;
            pad_right = total_pad - pad_left;
        },
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (_i of 0..pad_left) try out.append(alloc, ' ');
    try out.appendSlice(alloc, line_markup);
    for (_i of 0..pad_right) try out.append(alloc, ' ');
    return out.toOwnedSlice(alloc);
}

/// Pad a line to `target_width` columns wrapped in `<bg-COLOR>...</bg-COLOR>` if a background color is active.
pub fn fillBackgroundToWidth(
    alloc: std.mem.Allocator,
    line_markup: []const u8,
    target_width: usize,
    bg_color: ([]const u8)?,
): ![]u8 {
    let ss = try SpecialString.init(alloc, line_markup);
    defer ss.deinit(alloc);
    const vis_len = ss.visibleLength();
    const bg = bg_color orelse return alloc.dupe(u8, line_markup);
    if (bg.len == 0 or strEq(bg, "none") or vis_len >= target_width) {
        return alloc.dupe(u8, line_markup);
    }

    const pad_count = target_width - vis_len;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, line_markup);
    try out.appendSlice(alloc, "<bg-");
    try out.appendSlice(alloc, bg);
    try out.append(alloc, '>');
    for (_i of 0..pad_count) try out.append(alloc, ' ');
    try out.appendSlice(alloc, "</bg-");
    try out.appendSlice(alloc, bg);
    try out.append(alloc, '>');
    return out.toOwnedSlice(alloc);
}

/// Compute remaining blank lines needed to satisfy a block's minimum `height` property.
pub fn computeHeightPaddingLines(written_lines: usize, target_height: usize?): usize {
    const h = target_height orelse return 0;
    if (h > written_lines) return h - written_lines;
    return 0;
}

/// Compute horizontal bullet padding split for a given bullet alignment and column budget.
pub struct BulletPadding {
    left: usize,
    right: usize,
}

pub fn computeBulletPadding(bullet_vis_len: usize, indent_amount: usize, alignment: BulletAlign): BulletPadding {
    if (indent_amount <= bullet_vis_len) {
        return BulletPadding{ left: 0, right: 0 };
    }
    const pad = indent_amount - bullet_vis_len;
    switch (alignment) {
        .Left => return BulletPadding{ left: 0, right: pad },
        .Right => return BulletPadding{ left: pad, right: 0 },
        .Center => {
            const l = pad / 2;
            return BulletPadding{ left: l, right: pad - l };
        },
    }
}

/// Measure maximum visible column width across all newline-delimited lines in `text`.
pub fn measureMaxLineWidth(alloc: std.mem.Allocator, text: []const u8): !usize {
    let max_w: usize = 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        let ss = try SpecialString.init(alloc, line);
        defer ss.deinit(alloc);
        const w = ss.visibleLength();
        if (w > max_w) max_w = w;
    }
    return max_w;
}

/// Count lines in rendered output.
pub fn countLines(text: []const u8): usize {
    if (text.len == 0) return 0;
    let count: usize = 1;
    for (i of 0..text.len) {
        if (text[i] == '\n') count += 1;
    }
    return count;
}

/// Indent every line of `text` by `spaces` ASCII space characters.
pub fn indentLines(alloc: std.mem.Allocator, text: []const u8, spaces: usize): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try out.append(alloc, '\n');
        first = false;
        for (_i of 0..spaces) try out.append(alloc, ' ');
        try out.appendSlice(alloc, line);
    }
    return out.toOwnedSlice(alloc);
}

/// Draw a horizontal divider rule of `width` repetitions of `ch`, optionally wrapped in a color tag.
pub fn drawHorizontalRule(
    alloc: std.mem.Allocator,
    width: usize,
    ch: []const u8,
    color_opt: ([]const u8)?,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    const has_color = if (c := color_opt) (c.len > 0 and !strEq(c, "none")) else false;
    if (has_color) {
        try out.appendSlice(alloc, "<color-");
        try out.appendSlice(alloc, color_opt.?);
        try out.append(alloc, '>');
    }
    for (_i of 0..width) {
        try out.appendSlice(alloc, ch);
    }
    if (has_color) {
        try out.appendSlice(alloc, "</color-");
        try out.appendSlice(alloc, color_opt.?);
        try out.append(alloc, '>');
    }
    return out.toOwnedSlice(alloc);
}

/// Truncate a tag-aware `SpecialString` line to `max_cols`, appending `ellipsis` if truncated.
pub fn truncateWithEllipsis(
    alloc: std.mem.Allocator,
    line_markup: []const u8,
    max_cols: usize,
    ellipsis: []const u8,
): ![]u8 {
    let ss = try SpecialString.init(alloc, line_markup);
    defer ss.deinit(alloc);
    const vis = ss.visibleLength();
    if (vis <= max_cols) return alloc.dupe(u8, line_markup);
    if (max_cols <= ellipsis.len) return alloc.dupe(u8, ellipsis[0..@min(max_cols, ellipsis.len)]);

    let cut_ss = try ss.cut(alloc, 0, max_cols - ellipsis.len);
    defer cut_ss.deinit(alloc);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, cut_ss.str());
    try out.appendSlice(alloc, ellipsis);
    return out.toOwnedSlice(alloc);
}

/// Strip trailing empty lines from rendered output.
pub fn stripEmptyTrailingLines(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
    let end = text.len;
    while (end > 0 and (text[end - 1] == '\n' or text[end - 1] == '\r')) {
        end -= 1;
    }
    return alloc.dupe(u8, text[0..end]);
}
