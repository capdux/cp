// Low-level drawing primitives for the graphical snippet renderer:
// drawCodeLine, drawLine, drawRange, drawMultilineLine, gutter separators,
// substitution highlight styling, and line number formatting.
// Ported 1:1 from annotate-snippets/src/renderer/graphics.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Stylesheet } from "./stylesheet.cp";
import { Margin } from "./margin.cp";
import {
    ANONYMIZED_LINE_NUM,
    DecorStyle,
    ElementStyle,
    decodeUtf8At,
    appendUtf8Char,
    charCount,
    charWidth,
    strWidth,
    normalizeWhitespace,
    trimWhitespace,
    extraWidthFromTabs,
} from "./graphics_types.cp";
import { StyledBuffer } from "./styled_buffer.cp";
import { LineInfo, SubstitutionHighlight } from "./source_map.cp";
import { DisplaySuggestion } from "./preprocess.cp";

fn satSubUsize(a: usize, b: usize): usize {
    if (a > b) return a - b;
    return 0;
}

/// Shared configuration passed from `Renderer` to graphical drawing and layout passes.
pub struct RenderConfig {
    pub anonymized_origin_line_numbers: bool,
    pub anonymized_snippet_line_numbers: bool,
    pub term_width: usize,
    pub decor_style: DecorStyle,
    pub stylesheet: Stylesheet,
    pub hyperlink: bool,
    pub short_message: bool,
    pub no_graphics: bool,
}

/// Format a right-aligned line number (or `"LL"` when anonymized, or spaces when disabled).
pub fn maybeAnonymized(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    line_num: usize,
    max_line_num_len: usize,
    line_numbering: bool,
): []u8! {
    let num_buf: [32]u8 = undefined;
    let text: []const u8 = "";
    if (!line_numbering) {
        text = "";
    } else if (cfg.anonymized_snippet_line_numbers) {
        text = ANONYMIZED_LINE_NUM;
    } else {
        text = std.fmt.bufPrint(&num_buf, "{d}", .{line_num}) catch "";
    }

    const total_len = if (text.len > max_line_num_len) text.len else max_line_num_len;
    let out = try unsafe { alloc.alloc(u8, total_len) };
    const pad = total_len - text.len;
    for (i of 0..pad) {
        out[i] = ' ';
    }
    for (i of 0..text.len) {
        out[pad + i] = text[i];
    }
    return out;
}

/// Draw a horizontal range of repeated `symbol` characters from `col_from` to `col_to`.
pub fn drawRange(
    buffer: *StyledBuffer,
    symbol: u21,
    line: usize,
    col_from: usize,
    col_to: usize,
    style: ElementStyle,
): void! {
    if (col_from >= col_to) return;
    for (col of col_from..col_to) {
        try buffer.putc(line, col, symbol, style);
    }
}

/// Draw a single vertical multiline span connector bar at `(line, offset + depth - 1)`.
pub fn drawMultilineLine(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    offset: usize,
    depth: usize,
    style: ElementStyle,
    elided: bool,
): void! {
    let chr: u21 = '|';
    switch (cfg.decor_style) {
        .Ascii => {
            chr = '|';
        },
        .Unicode => {
            const is_primary_style = style.equals(ElementStyle.UnderlinePrimary) ||
                style.equals(ElementStyle.LabelPrimary);
            if (is_primary_style) {
                chr = if (elided) 0x2507 else 0x2503; // '┇' : '┃'
            } else {
                chr = if (elided) 0x2506 else 0x2502; // '┆' : '│'
            }
        },
    }
    try buffer.putc(line, offset + depth - 1, chr, style);
}

/// Draw the gutter column separator followed by a single space (`"| "` or `"│ "`).
pub fn drawColSeparator(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
): void! {
    let tmp: std.ArrayList(u8) = .empty;
    defer tmp.deinit(alloc);
    try appendUtf8Char(alloc, &tmp, cfg.decor_style.colSeparator());
    try tmp.append(alloc, ' ');
    try buffer.puts(line, col, tmp.items, ElementStyle.LineNumber);
}

/// Draw the gutter column separator character without trailing space.
pub fn drawColSeparatorNoSpace(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
): void! {
    const chr = cfg.decor_style.colSeparator();
    try drawColSeparatorNoSpaceWithStyle(buffer, chr, line, col, ElementStyle.LineNumber);
}

/// Draw the top-start gutter connector (`"|"` in ASCII, `"╭╴"` in Unicode).
pub fn drawColSeparatorStart(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
): void! {
    switch (cfg.decor_style) {
        .Ascii => {
            try drawColSeparatorNoSpaceWithStyle(buffer, '|', line, col, ElementStyle.LineNumber);
        },
        .Unicode => {
            try drawColSeparatorNoSpaceWithStyle(buffer, 0x256D, line, col, ElementStyle.LineNumber); // '╭'
            try drawColSeparatorNoSpaceWithStyle(buffer, 0x2574, line, col + 1, ElementStyle.LineNumber); // '╴'
        },
    }
}

/// Draw the bottom-end gutter connector (`"|"` in ASCII, `"╰╴"` in Unicode).
pub fn drawColSeparatorEnd(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
): void! {
    switch (cfg.decor_style) {
        .Ascii => {
            try drawColSeparatorNoSpaceWithStyle(buffer, '|', line, col, ElementStyle.LineNumber);
        },
        .Unicode => {
            try drawColSeparatorNoSpaceWithStyle(buffer, 0x2570, line, col, ElementStyle.LineNumber); // '╰'
            try drawColSeparatorNoSpaceWithStyle(buffer, 0x2574, line, col + 1, ElementStyle.LineNumber); // '╴'
        },
    }
}

/// Draw a single gutter character with explicit `style`.
pub fn drawColSeparatorNoSpaceWithStyle(
    buffer: *StyledBuffer,
    chr: u21,
    line: usize,
    col: usize,
    style: ElementStyle,
): void! {
    try buffer.putc(line, col, chr, style);
}

/// Draw the note/message connector (`"= "` in ASCII, `"├ "` or `"╰ "` in Unicode).
pub fn drawNoteSeparator(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
    is_cont: bool,
): void! {
    const sep = cfg.decor_style.noteSeparator(is_cont);
    try buffer.puts(line, col, sep, ElementStyle.LineNumber);
}

/// Draw the elided-lines separator (`"..."` at col 0 in ASCII, `"┆"` at `col - 2` in Unicode).
pub fn drawLineSeparator(
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    line: usize,
    col: usize,
): void! {
    switch (cfg.decor_style) {
        .Ascii => {
            try buffer.puts(line, 0, "...", ElementStyle.LineNumber);
        },
        .Unicode => {
            try buffer.puts(line, satSubUsize(col, 2), "┆", ElementStyle.LineNumber);
        },
    }
}

/// Apply `style` to each `SubstitutionHighlight` span on `row_num`, accounting for tabs.
pub fn styleSubstitutionHighlights(
    highlight_parts: []const SubstitutionHighlight,
    style: ElementStyle,
    row_num: usize,
    unnormalized_line: []const u8,
    max_line_num_len: usize,
    buffer: *StyledBuffer,
) {
    for (i of 0..highlight_parts.len) {
        const part = highlight_parts[i];
        if (part.start != part.end) {
            const extra_start = extraWidthFromTabs(unnormalized_line, part.start);
            const extra_end = extraWidthFromTabs(unnormalized_line, part.end);
            buffer.setStyleRange(
                row_num,
                max_line_num_len + 3 + part.start + extra_start,
                max_line_num_len + 3 + part.end + extra_end,
                style,
                true,
            );
        }
    }
}

/// Draw a single normalized source line into `buffer` with horizontal `margin` windowing
/// and left/right ellipsis indicators. Returns the effective left column offset `left`.
pub fn drawLine(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    source_string: []const u8,
    line_index: usize,
    line_offset: usize,
    width_offset: usize,
    code_offset: usize,
    max_line_num_len: usize,
    margin: Margin,
    line_numbering: bool,
): usize! {
    const line_len = strWidth(source_string);
    let left = margin.left(line_len);
    const right = margin.right(line_len);

    // Slice the visible UTF-8 window `[left, right)` by display column width.
    let skipped: usize = 0;
    let pos: usize = 0;
    while (pos < source_string.len && skipped < left) {
        const d = decodeUtf8At(source_string, pos);
        skipped += charWidth(d.cp);
        pos += d.len;
    }

    const window_start = pos;
    let taken: usize = 0;
    const max_take = satSubUsize(right, left);
    while (pos < source_string.len) {
        const d = decodeUtf8At(source_string, pos);
        const w = charWidth(d.cp);
        if (taken + w > max_take) break;
        taken += w;
        pos += d.len;
    }
    const code = source_string[window_start..pos];

    if (skipped > left) {
        left += skipped - left;
    }

    const placeholder = cfg.decor_style.marginStr();
    const padding = strWidth(placeholder);

    let width_taken: usize = 0;
    let bytes_taken: usize = 0;
    if (margin.wasCutLeft()) {
        let p: usize = 0;
        while (p < code.len) {
            const d = decodeUtf8At(code, p);
            width_taken += charWidth(d.cp);
            bytes_taken += d.len;
            p += d.len;
            if (width_taken >= padding) break;
        }
        try buffer.puts(line_offset, code_offset, placeholder, ElementStyle.LineNumber);
    }

    try buffer.puts(
        line_offset,
        code_offset + width_taken,
        code[bytes_taken..],
        ElementStyle.Quotation,
    );

    if (line_len > right) {
        // Walk characters of `code` in reverse to compute how many trailing chars to replace.
        let char_widths = ManagedVec<usize>.init(alloc);
        let p: usize = 0;
        while (p < code.len) {
            const d = decodeUtf8At(code, p);
            try char_widths.push(charWidth(d.cp));
            p += d.len;
        }
        let char_taken: usize = 0;
        let width_taken_inner: usize = 0;
        let idx = char_widths.items.len;
        while (idx > 0) {
            idx -= 1;
            width_taken_inner += char_widths.items[idx];
            char_taken += 1;
            if (width_taken_inner >= padding) break;
        }
        const visible_tail_chars = charCount(code[bytes_taken..]);
        const end_col = satSubUsize(code_offset + width_taken + visible_tail_chars, char_taken);
        try buffer.puts(line_offset, end_col, placeholder, ElementStyle.LineNumber);
    }

    const ln_str = try maybeAnonymized(alloc, cfg, line_index, max_line_num_len, line_numbering);
    defer { unsafe { alloc.free(ln_str); } }
    try buffer.puts(line_offset, 0, ln_str, ElementStyle.LineNumber);

    try drawColSeparatorNoSpace(cfg, buffer, line_offset, satSubUsize(width_offset, 2));

    return left;
}

/// Draw one code line of a suggestion block (`Diff`, multiline, `Add`, or `Underline`/`None`).
pub fn drawCodeLine(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    row_num: *usize,
    highlight_parts: []const SubstitutionHighlight,
    replaced_parts: []const std.ArrayList(SubstitutionHighlight),
    line_num: usize,
    line_to_add: []const u8,
    show_code_change: DisplaySuggestion,
    max_line_num_len: usize,
    file_lines: []const LineInfo,
    is_multiline: bool,
    line_numbering: bool,
): void! {
    if (show_code_change == DisplaySuggestion.Diff) {
        const remove_prefix_count = satSubUsize(file_lines.len, 1);
        for (index of 0..remove_prefix_count) {
            const line_to_remove = file_lines[index];
            const ln_str = try maybeAnonymized(
                alloc,
                cfg,
                line_num + index,
                max_line_num_len,
                line_numbering,
            );
            defer { unsafe { alloc.free(ln_str); } }
            try buffer.puts(row_num.* - 1, 0, ln_str, ElementStyle.LineNumber);
            try buffer.puts(row_num.* - 1, max_line_num_len + 1, "- ", ElementStyle.Removal);
            const norm = try normalizeWhitespace(alloc, line_to_remove.line);
            defer { unsafe { alloc.free(norm); } }
            try buffer.puts(row_num.* - 1, max_line_num_len + 3, norm, ElementStyle.NoStyle);
            if (index < replaced_parts.len) {
                styleSubstitutionHighlights(
                    replaced_parts[index].items,
                    ElementStyle.Removal,
                    row_num.* - 1,
                    line_to_remove.line,
                    max_line_num_len,
                    buffer,
                );
            }
            row_num.* += 1;
        }

        if (file_lines.len > 0) {
            const last_line = file_lines[file_lines.len - 1];
            const empty_sub: [0]SubstitutionHighlight = [];
            const last_replaced: []const SubstitutionHighlight = if (replaced_parts.len > 0)
                replaced_parts[replaced_parts.len - 1].items
            else
                &empty_sub;

            if (std.mem.eql(u8, last_line.line, line_to_add)) {
                row_num.* = satSubUsize(row_num.*, 2);
                styleSubstitutionHighlights(
                    last_replaced,
                    ElementStyle.Removal,
                    row_num.*,
                    last_line.line,
                    max_line_num_len,
                    buffer,
                );
            } else {
                const ln_str = try maybeAnonymized(
                    alloc,
                    cfg,
                    line_num + file_lines.len - 1,
                    max_line_num_len,
                    line_numbering,
                );
                defer { unsafe { alloc.free(ln_str); } }
                try buffer.puts(row_num.* - 1, 0, ln_str, ElementStyle.LineNumber);
                try buffer.puts(row_num.* - 1, max_line_num_len + 1, "- ", ElementStyle.Removal);
                const norm_last = try normalizeWhitespace(alloc, last_line.line);
                defer { unsafe { alloc.free(norm_last); } }
                try buffer.puts(row_num.* - 1, max_line_num_len + 3, norm_last, ElementStyle.NoStyle);
                styleSubstitutionHighlights(
                    last_replaced,
                    ElementStyle.Removal,
                    row_num.* - 1,
                    last_line.line,
                    max_line_num_len,
                    buffer,
                );

                if (trimWhitespace(line_to_add).len == 0) {
                    row_num.* = satSubUsize(row_num.*, 1);
                } else {
                    const add_ln_str = try maybeAnonymized(
                        alloc,
                        cfg,
                        line_num,
                        max_line_num_len,
                        line_numbering,
                    );
                    defer { unsafe { alloc.free(add_ln_str); } }
                    try buffer.puts(row_num.*, 0, add_ln_str, ElementStyle.LineNumber);
                    try buffer.puts(row_num.*, max_line_num_len + 1, "+ ", ElementStyle.Addition);
                    const norm_add = try normalizeWhitespace(alloc, line_to_add);
                    defer { unsafe { alloc.free(norm_add); } }
                    try buffer.append(row_num.*, norm_add, ElementStyle.NoStyle);
                }
            }
        }
    } else if (is_multiline) {
        const ln_str = try maybeAnonymized(alloc, cfg, line_num, max_line_num_len, line_numbering);
        defer { unsafe { alloc.free(ln_str); } }
        try buffer.puts(row_num.*, 0, ln_str, ElementStyle.LineNumber);

        const is_full_addition = highlight_parts.len == 1 &&
            highlight_parts[0].start == 0 &&
            highlight_parts[0].end == line_to_add.len;
        const is_empty_highlight = highlight_parts.len == 0 ||
            (highlight_parts.len == 1 && highlight_parts[0].start == 0 && highlight_parts[0].end == 0);

        if (is_full_addition) {
            try buffer.puts(row_num.*, max_line_num_len + 1, "+ ", ElementStyle.Addition);
        } else if (is_empty_highlight) {
            try drawColSeparatorNoSpace(cfg, buffer, row_num.*, max_line_num_len + 1);
        } else {
            let diff_buf: std.ArrayList(u8) = .empty;
            defer diff_buf.deinit(alloc);
            try appendUtf8Char(alloc, &diff_buf, cfg.decor_style.diffChar());
            try diff_buf.append(alloc, ' ');
            try buffer.puts(row_num.*, max_line_num_len + 1, diff_buf.items, ElementStyle.Addition);
        }

        const norm_add = try normalizeWhitespace(alloc, line_to_add);
        defer { unsafe { alloc.free(norm_add); } }
        try buffer.puts(row_num.*, max_line_num_len + 3, norm_add, ElementStyle.NoStyle);
    } else if (show_code_change == DisplaySuggestion.Add) {
        const ln_str = try maybeAnonymized(alloc, cfg, line_num, max_line_num_len, line_numbering);
        defer { unsafe { alloc.free(ln_str); } }
        try buffer.puts(row_num.*, 0, ln_str, ElementStyle.LineNumber);
        try buffer.puts(row_num.*, max_line_num_len + 1, "+ ", ElementStyle.Addition);
        const norm_add = try normalizeWhitespace(alloc, line_to_add);
        defer { unsafe { alloc.free(norm_add); } }
        try buffer.append(row_num.*, norm_add, ElementStyle.NoStyle);
    } else {
        const ln_str = try maybeAnonymized(alloc, cfg, line_num, max_line_num_len, line_numbering);
        defer { unsafe { alloc.free(ln_str); } }
        try buffer.puts(row_num.*, 0, ln_str, ElementStyle.LineNumber);
        try drawColSeparator(alloc, cfg, buffer, row_num.*, max_line_num_len + 1);
        const norm_add = try normalizeWhitespace(alloc, line_to_add);
        defer { unsafe { alloc.free(norm_add); } }
        try buffer.append(row_num.*, norm_add, ElementStyle.NoStyle);
    }

    styleSubstitutionHighlights(
        highlight_parts,
        ElementStyle.Addition,
        row_num.*,
        line_to_add,
        max_line_num_len,
        buffer,
    );

    row_num.* += 1;
}
