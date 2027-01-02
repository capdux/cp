// Extended Style modifiers, colorized HorizontalLine/VerticalLine builders,
// multi-segment ANSI-aware LineText, preset registry, and border equality/merging utilities.
// Ported from `tabled/src/settings/style/{builder.rs, border.rs, border_color.rs, horizontal_line.rs, vertical_line.rs, line_text.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    ANSIBuf,
    ANSIStr,
    AlignmentHorizontal,
    BorderAnsiBuf,
    BorderChar,
    BordersAnsiBuf,
    BordersChar,
    GridShape,
    HorizontalLineAnsiBuf,
    HorizontalLineChar,
    Offset,
    Position,
    SpannedConfig,
    VerticalLineAnsiBuf,
    VerticalLineChar,
    getCharWidth,
    getLineWidth,
    scanAnsiSequence,
} from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { ColoredConfig } from "./grid_config.cp";
import { HorizontalLine, LineOrientation, Style, TableBorder, VerticalLine } from "./style.cp";
import { decodeUtf8At, copyStruct } from "./util.cp";

/// Named style preset identifier for dynamic lookup and serialization.
pub enum StylePreset {
    Empty,
    Blank,
    Ascii,
    Psql,
    Markdown,
    Modern,
    ModernRounded,
    Sharp,
    Rounded,
    Extended,
    Dots,
    ReStructuredText,
    AsciiRounded,

    /// Returns the concrete `Style` corresponding to this preset.
    pub fn toStyle(): Style {
        switch (_) {
            .Empty => return Style.empty(),
            .Blank => return Style.blank(),
            .Ascii => return Style.ascii(),
            .Psql => return Style.psql(),
            .Markdown => return Style.markdown(),
            .Modern => return Style.modern(),
            .ModernRounded => return Style.modernRounded(),
            .Sharp => return Style.sharp(),
            .Rounded => return Style.rounded(),
            .Extended => return Style.extended(),
            .Dots => return Style.dots(),
            .ReStructuredText => return Style.reStructuredText(),
            .AsciiRounded => return Style.asciiRounded(),
        }
    }

    /// Returns the canonical lowercase preset name.
    pub fn name(): []const u8 {
        switch (_) {
            .Empty => return "empty",
            .Blank => return "blank",
            .Ascii => return "ascii",
            .Psql => return "psql",
            .Markdown => return "markdown",
            .Modern => return "modern",
            .ModernRounded => return "modern_rounded",
            .Sharp => return "sharp",
            .Rounded => return "rounded",
            .Extended => return "extended",
            .Dots => return "dots",
            .ReStructuredText => return "re_structured_text",
            .AsciiRounded => return "ascii_rounded",
        }
    }

    /// Looks up a `StylePreset` by case-insensitive name (supporting hyphens and underscores).
    pub static fn fromName(s: []const u8): StylePreset? {
        if (std.ascii.eqlIgnoreCase(s, "empty")) return .Empty;
        if (std.ascii.eqlIgnoreCase(s, "blank")) return .Blank;
        if (std.ascii.eqlIgnoreCase(s, "ascii")) return .Ascii;
        if (std.ascii.eqlIgnoreCase(s, "psql")) return .Psql;
        if (std.ascii.eqlIgnoreCase(s, "markdown") || std.ascii.eqlIgnoreCase(s, "md")) return .Markdown;
        if (std.ascii.eqlIgnoreCase(s, "modern")) return .Modern;
        if (std.ascii.eqlIgnoreCase(s, "modern_rounded") || std.ascii.eqlIgnoreCase(s, "modern-rounded")) return .ModernRounded;
        if (std.ascii.eqlIgnoreCase(s, "sharp")) return .Sharp;
        if (std.ascii.eqlIgnoreCase(s, "rounded")) return .Rounded;
        if (std.ascii.eqlIgnoreCase(s, "extended") || std.ascii.eqlIgnoreCase(s, "double")) return .Extended;
        if (std.ascii.eqlIgnoreCase(s, "dots")) return .Dots;
        if (std.ascii.eqlIgnoreCase(s, "re_structured_text") || std.ascii.eqlIgnoreCase(s, "rst")) return .ReStructuredText;
        if (std.ascii.eqlIgnoreCase(s, "ascii_rounded") || std.ascii.eqlIgnoreCase(s, "ascii-rounded")) return .AsciiRounded;
        return null;
    }
}

/// Colorized horizontal line specification (border characters + per-part ANSI colors).
pub struct ColoredHorizontalLine {
    pub chars: HorizontalLineChar = HorizontalLineChar.empty(),
    pub colors: HorizontalLineAnsiBuf = HorizontalLineAnsiBuf.empty(),

    pub static fn empty(): ColoredHorizontalLine {
        return ColoredHorizontalLine {};
    }

    pub static fn fromLine(line: HorizontalLine): ColoredHorizontalLine {
        return ColoredHorizontalLine {
            .chars = line.inner,
            .colors = HorizontalLineAnsiBuf.empty(),
        };
    }

    pub static fn full(m: u21, inter: u21, l: u21, r: u21, clr: Color): ColoredHorizontalLine {
        return ColoredHorizontalLine {
            .chars = HorizontalLineChar.full(m, inter, l, r),
            .colors = HorizontalLineAnsiBuf.filled(clr.toAnsiBuf()),
        };
    }

    pub fn colorAll(clr: Color): ColoredHorizontalLine {
        let copy = copyStruct(ColoredHorizontalLine, _);
        copy.colors = HorizontalLineAnsiBuf.filled(clr.toAnsiBuf());
        return copy;
    }

    pub fn colorMain(clr: Color): ColoredHorizontalLine {
        let copy = copyStruct(ColoredHorizontalLine, _);
        copy.colors.main = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorIntersection(clr: Color): ColoredHorizontalLine {
        let copy = copyStruct(ColoredHorizontalLine, _);
        copy.colors.intersection = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorLeft(clr: Color): ColoredHorizontalLine {
        let copy = copyStruct(ColoredHorizontalLine, _);
        copy.colors.left = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorRight(clr: Color): ColoredHorizontalLine {
        let copy = copyStruct(ColoredHorizontalLine, _);
        copy.colors.right = clr.toAnsiBuf();
        return copy;
    }

    pub fn applyRow(alloc: std.mem.Allocator, cfg: *SpannedConfig, row: usize): !void {
        try cfg.insertHorizontalLine(alloc, row, _.chars);
        try cfg.borders_colors.insertHorizontalLine(alloc, row, _.colors);
    }
}

/// Colorized vertical line specification (border characters + per-part ANSI colors).
pub struct ColoredVerticalLine {
    pub chars: VerticalLineChar = VerticalLineChar.empty(),
    pub colors: VerticalLineAnsiBuf = VerticalLineAnsiBuf.empty(),

    pub static fn empty(): ColoredVerticalLine {
        return ColoredVerticalLine {};
    }

    pub static fn fromLine(line: VerticalLine): ColoredVerticalLine {
        return ColoredVerticalLine {
            .chars = line.inner,
            .colors = VerticalLineAnsiBuf.empty(),
        };
    }

    pub static fn full(m: u21, inter: u21, t: u21, b: u21, clr: Color): ColoredVerticalLine {
        return ColoredVerticalLine {
            .chars = VerticalLineChar.full(m, inter, t, b),
            .colors = VerticalLineAnsiBuf.filled(clr.toAnsiBuf()),
        };
    }

    pub fn colorAll(clr: Color): ColoredVerticalLine {
        let copy = copyStruct(ColoredVerticalLine, _);
        copy.colors = VerticalLineAnsiBuf.filled(clr.toAnsiBuf());
        return copy;
    }

    pub fn colorMain(clr: Color): ColoredVerticalLine {
        let copy = copyStruct(ColoredVerticalLine, _);
        copy.colors.main = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorIntersection(clr: Color): ColoredVerticalLine {
        let copy = copyStruct(ColoredVerticalLine, _);
        copy.colors.intersection = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorTop(clr: Color): ColoredVerticalLine {
        let copy = copyStruct(ColoredVerticalLine, _);
        copy.colors.top = clr.toAnsiBuf();
        return copy;
    }

    pub fn colorBottom(clr: Color): ColoredVerticalLine {
        let copy = copyStruct(ColoredVerticalLine, _);
        copy.colors.bottom = clr.toAnsiBuf();
        return copy;
    }

    pub fn applyColumn(alloc: std.mem.Allocator, cfg: *SpannedConfig, col: usize): !void {
        try cfg.insertVerticalLine(alloc, col, _.chars);
        try cfg.borders_colors.insertVerticalLine(alloc, col, _.colors);
    }
}

pub struct ExtraHorizontalLine {
    pub row: usize,
    pub line: ColoredHorizontalLine,
}

pub struct ExtraVerticalLine {
    pub col: usize,
    pub line: ColoredVerticalLine,
}

/// Fluent mutable style modifier supporting arbitrary runtime border mutations,
/// frame overlays, selective corner/intersection removal, and style composition.
/// Mirrors `tabled::settings::style::Style` builder extensions.
pub struct StyleModifier {
    pub base: Style = Style.empty(),
    pub border_colors: BordersAnsiBuf = BordersAnsiBuf.empty(),
    pub has_colors: bool = false,
    pub extra_horizontals: ManagedVec<ExtraHorizontalLine>? = null,
    pub extra_verticals: ManagedVec<ExtraVerticalLine>? = null,

    pub static fn fromStyle(s: Style): StyleModifier {
        return StyleModifier {
            .base = s,
        };
    }

    pub static fn fromPreset(preset: StylePreset): StyleModifier {
        return StyleModifier.fromStyle(preset.toStyle());
    }

    fn ensureHorizontals(*_, alloc: std.mem.Allocator): *ManagedVec<ExtraHorizontalLine> {
        if (_.extra_horizontals == null) {
            _.extra_horizontals = ManagedVec<ExtraHorizontalLine>.init(alloc);
        }
        return &_.extra_horizontals.?;
    }

    fn ensureVerticals(*_, alloc: std.mem.Allocator): *ManagedVec<ExtraVerticalLine> {
        if (_.extra_verticals == null) {
            _.extra_verticals = ManagedVec<ExtraVerticalLine>.init(alloc);
        }
        return &_.extra_verticals.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.extra_horizontals != null) {
            _.extra_horizontals.?.deinit();
            _.extra_horizontals = null;
        }
        if (_.extra_verticals != null) {
            _.extra_verticals.?.deinit();
            _.extra_verticals = null;
        }
    }

    /// Sets the outer frame characters from a `TableBorder` while preserving inner grid lines.
    pub fn frame(*_, b: TableBorder): *StyleModifier {
        if (c := b.chars.top) _.base.borders.top = c;
        if (c := b.chars.bottom) _.base.borders.bottom = c;
        if (c := b.chars.left) _.base.borders.left = c;
        if (c := b.chars.right) _.base.borders.right = c;
        if (c := b.chars.left_top_corner) _.base.borders.top_left = c;
        if (c := b.chars.right_top_corner) _.base.borders.top_right = c;
        if (c := b.chars.left_bottom_corner) _.base.borders.bottom_left = c;
        if (c := b.chars.right_bottom_corner) _.base.borders.bottom_right = c;
        return _;
    }

    /// Removes all four corner characters.
    pub fn removeCorners(*_): *StyleModifier {
        _.base.borders.top_left = null;
        _.base.borders.top_right = null;
        _.base.borders.bottom_left = null;
        _.base.borders.bottom_right = null;
        return _;
    }

    /// Removes all edge intersection characters (`top`, `bottom`, `left`, `right`, center).
    pub fn removeAllIntersections(*_): *StyleModifier {
        _.base.borders.top_intersection = null;
        _.base.borders.bottom_intersection = null;
        _.base.borders.left_intersection = null;
        _.base.borders.right_intersection = null;
        _.base.borders.intersection = null;
        return _;
    }

    /// Sets uniform ANSI color across all border elements.
    pub fn colorAll(*_, clr: Color): *StyleModifier {
        _.border_colors = BordersAnsiBuf.filled(clr.toAnsiBuf());
        _.has_colors = true;
        return _;
    }

    /// Sets ANSI color for the outer frame only (top, bottom, left, right, corners).
    pub fn colorFrame(*_, clr: Color): *StyleModifier {
        const ab = clr.toAnsiBuf();
        _.border_colors.top = ab;
        _.border_colors.bottom = ab;
        _.border_colors.left = ab;
        _.border_colors.right = ab;
        _.border_colors.top_left = ab;
        _.border_colors.top_right = ab;
        _.border_colors.bottom_left = ab;
        _.border_colors.bottom_right = ab;
        _.has_colors = true;
        return _;
    }

    /// Sets ANSI color for inner grid lines only (horizontal, vertical, intersections).
    pub fn colorInner(*_, clr: Color): *StyleModifier {
        const ab = clr.toAnsiBuf();
        _.border_colors.horizontal = ab;
        _.border_colors.vertical = ab;
        _.border_colors.intersection = ab;
        _.border_colors.top_intersection = ab;
        _.border_colors.bottom_intersection = ab;
        _.border_colors.left_intersection = ab;
        _.border_colors.right_intersection = ab;
        _.has_colors = true;
        return _;
    }

    /// Appends a colorized horizontal line override at `row`.
    pub fn addHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, line: ColoredHorizontalLine): !*StyleModifier {
        try _.ensureHorizontals(alloc).push(ExtraHorizontalLine { .row = row, .line = line });
        return _;
    }

    /// Appends a colorized vertical line override at `col`.
    pub fn addVerticalLine(*_, alloc: std.mem.Allocator, col: usize, line: ColoredVerticalLine): !*StyleModifier {
        try _.ensureVerticals(alloc).push(ExtraVerticalLine { .col = col, .line = line });
        return _;
    }

    /// Overlays non-null border characters from `other` onto this modifier.
    pub fn merge(*_, other: Style): *StyleModifier {
        const ob = other.borders;
        if (c := ob.top) _.base.borders.top = c;
        if (c := ob.top_left) _.base.borders.top_left = c;
        if (c := ob.top_right) _.base.borders.top_right = c;
        if (c := ob.top_intersection) _.base.borders.top_intersection = c;
        if (c := ob.bottom) _.base.borders.bottom = c;
        if (c := ob.bottom_left) _.base.borders.bottom_left = c;
        if (c := ob.bottom_right) _.base.borders.bottom_right = c;
        if (c := ob.bottom_intersection) _.base.borders.bottom_intersection = c;
        if (c := ob.horizontal) _.base.borders.horizontal = c;
        if (c := ob.left_intersection) _.base.borders.left_intersection = c;
        if (c := ob.right_intersection) _.base.borders.right_intersection = c;
        if (c := ob.intersection) _.base.borders.intersection = c;
        if (c := ob.left) _.base.borders.left = c;
        if (c := ob.right) _.base.borders.right = c;
        if (c := ob.vertical) _.base.borders.vertical = c;
        return _;
    }

    /// Applies the complete style and any colorized line overrides to `cfg`.
    pub fn apply(alloc: std.mem.Allocator, cfg: *ColoredConfig): !void {
        try _.base.apply(alloc, cfg);
        if (_.has_colors) {
            cfg.setBordersColor(_.border_colors);
        }
        if (ehs := _.extra_horizontals) {
            for (eh of ehs.items) {
                try eh.line.applyRow(alloc, cfg.asSpannedMut(), eh.row);
            }
        }
        if (evs := _.extra_verticals) {
            for (ev of evs.items) {
                try ev.line.applyColumn(alloc, cfg.asSpannedMut(), ev.col);
            }
        }
    }
}

/// Anchored border label writer that places aligned, optionally colored text onto any
/// horizontal or vertical border line, supporting column-aligned or full-width placement.
/// Mirrors advanced `tabled::settings::style::LineText` behaviors.
pub struct BorderLabel {
    pub text: []const u8,
    pub row_line: usize = 0,
    pub col_index: usize? = null,
    pub alignment: AlignmentHorizontal = .Left,
    pub color: Color? = null,
    pub padding: usize = 1,

    pub static fn top(text: []const u8): BorderLabel {
        return BorderLabel {
            .text = text,
            .row_line = 0,
        };
    }

    pub static fn onRow(row_line: usize, text: []const u8): BorderLabel {
        return BorderLabel {
            .text = text,
            .row_line = row_line,
        };
    }

    pub fn inColumn(col: usize): BorderLabel {
        let copy = copyStruct(BorderLabel, _);
        copy.col_index = col;
        return copy;
    }

    pub fn setAlignment(a: AlignmentHorizontal): BorderLabel {
        let copy = copyStruct(BorderLabel, _);
        copy.alignment = a;
        return copy;
    }

    pub fn colored(clr: Color): BorderLabel {
        let copy = copyStruct(BorderLabel, _);
        copy.color = clr;
        return copy;
    }

    pub fn pad(p: usize): BorderLabel {
        let copy = copyStruct(BorderLabel, _);
        copy.padding = p;
        return copy;
    }

    /// Writes this label onto `cfg`'s horizontal border line using computed `col_widths`.
    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig, col_widths: []const usize): !void {
        const n_cols = col_widths.len;
        if (n_cols == 0) return;

        const has_left = cfg.hasVertical(0, n_cols);
        const label_w = getLineWidth(_.text);

        let region_start: usize = if (has_left) 1 else 0;
        let region_w: usize = 0;

        if (target_col := _.col_index) {
            if (target_col >= n_cols) return;
            let c: usize = 0;
            while (c < target_col) {
                defer c += 1;
                region_start += col_widths[c];
                if (cfg.hasVertical(c + 1, n_cols)) region_start += 1;
            }
            region_w = col_widths[target_col];
        } else {
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                region_w += col_widths[c];
                if (c + 1 < n_cols && cfg.hasVertical(c + 1, n_cols)) {
                    region_w += 1;
                }
            }
        }

        let offset_x = region_start;
        if (region_w > label_w) {
            switch (_.alignment) {
                .Left => {
                    const pad_x = if (region_w > label_w + _.padding) _.padding else 0;
                    offset_x = region_start + pad_x;
                },
                .Right => {
                    const pad_x = if (region_w > label_w + _.padding) _.padding else 0;
                    offset_x = region_start + region_w - label_w - pad_x;
                },
                .Center => {
                    offset_x = region_start + (region_w - label_w) / 2;
                },
            }
        }

        let idx: usize = 0;
        let cursor: usize = 0;
        while (idx < _.text.len) {
            if (_.text[idx] == 0x1b) {
                const seq = scanAnsiSequence(_.text, idx);
                if (seq > 0) {
                    idx += seq;
                    continue;
                }
            }
            const decoded = decodeUtf8At(_.text, idx);
            if (decoded.len == 0) break;
            idx += decoded.len;

            const off = Offset.start(offset_x + cursor);
            const pos = Position.init(_.row_line, 0);
            try cfg.setHorizontalChar(alloc, pos, off, decoded.cp);
            if (clr := _.color) {
                try cfg.setHorizontalCharColor(alloc, pos, off, clr.toAnsiBuf());
            }
            const cw = getCharWidth(decoded.cp);
            cursor += if (cw == 0) 1 else cw;
        }
    }
}

/// Box-drawing character set family for automatic border intersection synthesis.
pub enum BoxFamily {
    Ascii,
    Light,
    Heavy,
    Double,
    Rounded,

    /// Returns the box-drawing glyph matching the 4-bit connectivity mask `(up, right, down, left)`.
    pub fn glyphForMask(up: bool, right: bool, down: bool, left: bool): u21 {
        const mask: u4 =
            (if (up) @as(u4, 1) else 0) |
            (if (right) @as(u4, 2) else 0) |
            (if (down) @as(u4, 4) else 0) |
            (if (left) @as(u4, 8) else 0);

        switch (_) {
            .Ascii => {
                if (mask == 0) return ' ';
                if (mask == 5 || mask == 1 || mask == 4) return '|';
                if (mask == 10 || mask == 2 || mask == 8) return '-';
                return '+';
            },
            .Light => {
                switch (mask) {
                    0 => return ' ',
                    1, 4, 5 => return '│',
                    2, 8, 10 => return '─',
                    6 => return '┌',
                    12 => return '┐',
                    3 => return '└',
                    9 => return '┘',
                    7 => return '├',
                    13 => return '┤',
                    14 => return '┬',
                    11 => return '┴',
                    15 => return '┼',
                }
            },
            .Rounded => {
                switch (mask) {
                    0 => return ' ',
                    1, 4, 5 => return '│',
                    2, 8, 10 => return '─',
                    6 => return '╭',
                    12 => return '╮',
                    3 => return '╰',
                    9 => return '╯',
                    7 => return '├',
                    13 => return '┤',
                    14 => return '┬',
                    11 => return '┴',
                    15 => return '┼',
                }
            },
            .Heavy => {
                switch (mask) {
                    0 => return ' ',
                    1, 4, 5 => return '┃',
                    2, 8, 10 => return '━',
                    6 => return '┏',
                    12 => return '┓',
                    3 => return '┗',
                    9 => return '┛',
                    7 => return '┣',
                    13 => return '┫',
                    14 => return '┳',
                    11 => return '┻',
                    15 => return '╋',
                }
            },
            .Double => {
                switch (mask) {
                    0 => return ' ',
                    1, 4, 5 => return '║',
                    2, 8, 10 => return '═',
                    6 => return '╔',
                    12 => return '╗',
                    3 => return '╚',
                    9 => return '╝',
                    7 => return '╠',
                    13 => return '╣',
                    14 => return '╦',
                    11 => return '╩',
                    15 => return '╬',
                }
            },
        }
    }

    /// Generates a full `Style` from this `BoxFamily`.
    pub fn toStyle(): Style {
        switch (_) {
            .Ascii => return Style.ascii(),
            .Light => return Style.modern(),
            .Rounded => return Style.modernRounded(),
            .Double => return Style.extended(),
            .Heavy => {
                return Style.modern()
                    .top('━')
                    .bottom('━')
                    .horizontal('━')
                    .left('┃')
                    .right('┃')
                    .vertical('┃')
                    .cornerTopLeft('┏')
                    .cornerTopRight('┓')
                    .cornerBottomLeft('┗')
                    .cornerBottomRight('┛')
                    .intersectionTop('┳')
                    .intersectionBottom('┻')
                    .intersectionLeft('┣')
                    .intersectionRight('┫')
                    .intersection('╋');
            },
        }
    }
}

/// Compares two `BordersChar` structs for exact character equality.
pub fn bordersEqual(a: BordersChar, b: BordersChar): bool {
    return optU21Eq(a.top, b.top) &&
        optU21Eq(a.top_left, b.top_left) &&
        optU21Eq(a.top_right, b.top_right) &&
        optU21Eq(a.top_intersection, b.top_intersection) &&
        optU21Eq(a.bottom, b.bottom) &&
        optU21Eq(a.bottom_left, b.bottom_left) &&
        optU21Eq(a.bottom_right, b.bottom_right) &&
        optU21Eq(a.bottom_intersection, b.bottom_intersection) &&
        optU21Eq(a.horizontal, b.horizontal) &&
        optU21Eq(a.left_intersection, b.left_intersection) &&
        optU21Eq(a.right_intersection, b.right_intersection) &&
        optU21Eq(a.intersection, b.intersection) &&
        optU21Eq(a.left, b.left) &&
        optU21Eq(a.right, b.right) &&
        optU21Eq(a.vertical, b.vertical);
}

fn optU21Eq(a: u21?, b: u21?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}
