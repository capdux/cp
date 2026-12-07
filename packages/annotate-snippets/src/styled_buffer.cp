// 2D character/style canvas (`StyledBuffer`) for composing diagnostic graphics.
// Ported 1:1 from annotate-snippets/src/renderer/styled_buffer.rs.

const std = @import("std");
import { SgrStyle } from "cap:ansi";
import { Stylesheet, stylesEqual, appendStyleOpen, appendStyleReset } from "./stylesheet.cp";
import { Level } from "./level.cp";
import {
    ElementStyle,
    decodeUtf8At,
    appendUtf8Char,
    charCount,
} from "./graphics_types.cp";

/// A single Unicode character cell with an associated semantic `ElementStyle`.
pub struct StyledChar {
    pub ch: u21,
    pub style: ElementStyle,

    pub static fn init(ch: u21, style: ElementStyle): StyledChar {
        return StyledChar { ch: ch, style: style };
    }

    pub static fn space(): StyledChar {
        return StyledChar { ch: ' ', style: ElementStyle.NoStyle };
    }

    pub fn equals(other: StyledChar): bool {
        return _.ch == other.ch && _.style.equals(other.style);
    }
}

/// 2D grid of `StyledChar` rows that renders to a UTF-8 + ANSI escape string.
pub struct StyledBuffer {
    pub alloc: std.mem.Allocator,
    pub lines: std.ArrayList(std.ArrayList(StyledChar)),

    /// Create an empty `StyledBuffer`.
    pub static fn init(alloc: std.mem.Allocator): StyledBuffer {
        return StyledBuffer {
            alloc: alloc,
            lines: .empty,
        };
    }

    /// Release all row buffers and the line list.
    pub fn deinit(*_) {
        for (i of 0.._.lines.items.len) {
            _.lines.items[i].deinit(_.alloc);
        }
        _.lines.deinit(_.alloc);
    }

    /// Ensure at least `line + 1` rows exist in the buffer.
    pub fn ensureLines(*_, line: usize): void! {
        while (_.lines.items.len <= line) {
            try _.lines.append(_.alloc, .empty);
        }
    }

    /// Render the entire 2D buffer into `out`, coalescing adjacent identical ANSI styles.
    pub fn render(
        alloc: std.mem.Allocator,
        level: Level,
        stylesheet: Stylesheet,
        out: *std.ArrayList(u8),
    ): void! {
        let total_chars: usize = 0;
        for (i of 0.._.lines.items.len) {
            total_chars += _.lines.items[i].items.len + 1;
        }
        try out.ensureUnusedCapacity(alloc, total_chars);

        const num_lines = _.lines.items.len;
        for (i of 0..num_lines) {
            const line = _.lines.items[i].items;
            let current_style: SgrStyle = stylesheet.none;
            for (j of 0..line.len) {
                const cell = line[j];
                const ch_style = cell.style.colorSpec(level, stylesheet);
                if (!stylesEqual(ch_style, current_style)) {
                    if (line.len > 0) {
                        try appendStyleReset(alloc, out, current_style);
                    }
                    current_style = ch_style;
                    try appendStyleOpen(alloc, out, current_style);
                }
                try appendUtf8Char(alloc, out, cell.ch);
            }
            try appendStyleReset(alloc, out, current_style);
            if (i + 1 != num_lines) {
                try out.append(alloc, '\n');
            }
        }
    }

    /// Render the buffer directly to a newly allocated `[]u8`.
    pub fn renderToOwned(
        alloc: std.mem.Allocator,
        level: Level,
        stylesheet: Stylesheet,
    ): []u8! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.render(alloc, level, stylesheet, &out);
        return out.toOwnedSlice(alloc);
    }

    /// Place a single codepoint `chr` with `style` at `(line, col)`, padding with spaces.
    pub fn putc(*_, line: usize, col: usize, chr: u21, style: ElementStyle): void! {
        try _.ensureLines(line);
        let row = &_.lines.items[line];
        while (row.items.len <= col) {
            try row.append(_.alloc, StyledChar.space());
        }
        row.items[col] = StyledChar.init(chr, style);
    }

    /// Place a UTF-8 string `text` with `style` starting at `(line, col)`.
    /// Blank strings are ignored so they do not add trailing whitespace.
    pub fn puts(*_, line: usize, col: usize, text: []const u8, style: ElementStyle): void! {
        if (text.len == 0) {
            return;
        }

        try _.ensureLines(line);
        let row = &_.lines.items[line];
        const count = charCount(text);
        const new_len = col + count;
        while (row.items.len < new_len) {
            try row.append(_.alloc, StyledChar.space());
        }

        let offset: usize = 0;
        let pos: usize = 0;
        while (pos < text.len) {
            const d = decodeUtf8At(text, pos);
            row.items[col + offset] = StyledChar.init(d.cp, style);
            offset += 1;
            pos += d.len;
        }
    }

    /// Append `text` with `style` to the end of `line` (creating lines if needed).
    pub fn append(*_, line: usize, text: []const u8, style: ElementStyle): void! {
        if (line >= _.lines.items.len) {
            try _.puts(line, 0, text, style);
        } else {
            const col = _.lines.items[line].items.len;
            try _.puts(line, col, text, style);
        }
    }

    /// Splice `text` (styled as `LineNumber`) into `line` replacing columns `[start, end)`.
    pub fn replace(*_, line: usize, start: usize, end: usize, text: []const u8): void! {
        if (start == end) {
            return;
        }
        if (line >= _.lines.items.len) {
            return;
        }
        let row = &_.lines.items[line];
        if (start > row.items.len || end > row.items.len || start > end) {
            return;
        }

        let replacement_cells: std.ArrayList(StyledChar) = .empty;
        defer replacement_cells.deinit(_.alloc);

        let pos: usize = 0;
        while (pos < text.len) {
            const d = decodeUtf8At(text, pos);
            try replacement_cells.append(_.alloc, StyledChar.init(d.cp, ElementStyle.LineNumber));
            pos += d.len;
        }

        try row.replaceRange(_.alloc, start, end - start, replacement_cells.items);
    }

    /// Return the current number of lines in this buffer.
    pub fn numLines(): usize {
        return _.lines.items.len;
    }

    /// Return the number of character cells on `line` (0 if out of bounds).
    pub fn lineLen(line: usize): usize {
        if (line >= _.lines.items.len) return 0;
        return _.lines.items[line].items.len;
    }

    /// Apply `style` across columns `[col_start, col_end)` on `line`.
    pub fn setStyleRange(
        *_,
        line: usize,
        col_start: usize,
        col_end: usize,
        style: ElementStyle,
        overwrite: bool,
    ) {
        if (col_start >= col_end) return;
        for (col of col_start..col_end) {
            _.setStyle(line, col, style, overwrite);
        }
    }

    /// Apply `style` to cell `(line, col)` if it exists and either `overwrite` is true
    /// or its existing style is `NoStyle` or `Quotation`.
    pub fn setStyle(*_, line: usize, col: usize, style: ElementStyle, overwrite: bool) {
        if (line >= _.lines.items.len) return;
        let row = &_.lines.items[line];
        if (col >= row.items.len) return;
        if (overwrite || row.items[col].style.isOverwritable()) {
            row.items[col].style = style;
        }
    }
}
