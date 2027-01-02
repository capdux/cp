// Table border styles, presets, line overrides, and span border correction.
// Ported from `tabled/src/settings/style/{mod.rs, builder.rs, border.rs, horizontal_line.rs, vertical_line.rs, line_char.rs, line_text.rs}`
// and `tabled/src/settings/themes/border_correction.rs`.

const std = @import("std");
import { ManagedAutoMap } from "cap:col";
import {
    ANSIBuf,
    ANSIStr,
    BorderAnsiBuf,
    BorderChar,
    BordersAnsiBuf,
    BordersChar,
    GridShape,
    HorizontalLineChar,
    Offset,
    Position,
    SpannedConfig,
    VerticalLineChar,
    getCharWidth,
    scanAnsiSequence,
} from "../../papergrid/src/index.cp";
import { ColoredConfig } from "./grid_config.cp";
import { decodeUtf8At, copyStruct } from "./util.cp";

/// Maximum inline horizontal/vertical custom line overrides stored on a `Style` value.
pub const MAX_STYLE_LINES: usize = 16;

/// A single indexed horizontal line override on a `Style`.
pub struct IndexedHorizontalLine {
    pub index: usize = 0,
    pub line: HorizontalLineChar = HorizontalLineChar.empty(),
}

/// A single indexed vertical line override on a `Style`.
pub struct IndexedVerticalLine {
    pub index: usize = 0,
    pub line: VerticalLineChar = VerticalLineChar.empty(),
}

/// Fluent builder for horizontal border lines.
/// Mirrors `tabled::settings::style::HorizontalLine`.
pub struct HorizontalLine {
    pub inner: HorizontalLineChar = HorizontalLineChar.empty(),

    pub static fn empty(): HorizontalLine {
        return HorizontalLine { .inner = HorizontalLineChar.empty() };
    }

    pub static fn new(m: u21?, inter: u21?, l: u21?, r: u21?): HorizontalLine {
        return HorizontalLine {
            .inner = HorizontalLineChar.init(m, inter, l, r),
        };
    }

    pub static fn full(m: u21, inter: u21, l: u21, r: u21): HorizontalLine {
        return HorizontalLine {
            .inner = HorizontalLineChar.full(m, inter, l, r),
        };
    }

    pub static fn filled(c: u21): HorizontalLine {
        return HorizontalLine {
            .inner = HorizontalLineChar.filled(c),
        };
    }

    pub static fn inherit(style: Style): HorizontalLine {
        return HorizontalLine {
            .inner = HorizontalLineChar.init(
                style.borders.horizontal,
                style.borders.intersection,
                style.borders.left_intersection,
                style.borders.right_intersection,
            ),
        };
    }

    pub fn main(c: u21): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.main = c;
        return copy;
    }

    pub fn intersection(c: u21): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.intersection = c;
        return copy;
    }

    pub fn left(c: u21): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.left = c;
        return copy;
    }

    pub fn right(c: u21): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.right = c;
        return copy;
    }

    pub fn removeMain(): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.main = null;
        return copy;
    }

    pub fn removeIntersection(): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.intersection = null;
        return copy;
    }

    pub fn removeLeft(): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.left = null;
        return copy;
    }

    pub fn removeRight(): HorizontalLine {
        let copy = copyStruct(HorizontalLine, _);
        copy.inner.right = null;
        return copy;
    }

    pub fn intoInner(): HorizontalLineChar {
        return _.inner;
    }
}

/// Fluent builder for vertical border lines.
/// Mirrors `tabled::settings::style::VerticalLine`.
pub struct VerticalLine {
    pub inner: VerticalLineChar = VerticalLineChar.empty(),

    pub static fn empty(): VerticalLine {
        return VerticalLine { .inner = VerticalLineChar.empty() };
    }

    pub static fn new(m: u21?, inter: u21?, t: u21?, b: u21?): VerticalLine {
        return VerticalLine {
            .inner = VerticalLineChar.init(m, inter, t, b),
        };
    }

    pub static fn full(m: u21, inter: u21, t: u21, b: u21): VerticalLine {
        return VerticalLine {
            .inner = VerticalLineChar.full(m, inter, t, b),
        };
    }

    pub static fn filled(c: u21): VerticalLine {
        return VerticalLine {
            .inner = VerticalLineChar.filled(c),
        };
    }

    pub static fn inherit(style: Style): VerticalLine {
        return VerticalLine {
            .inner = VerticalLineChar.init(
                style.borders.vertical,
                style.borders.intersection,
                style.borders.top_intersection,
                style.borders.bottom_intersection,
            ),
        };
    }

    pub fn main(c: u21): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.main = c;
        return copy;
    }

    pub fn intersection(c: u21): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.intersection = c;
        return copy;
    }

    pub fn top(c: u21): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.top = c;
        return copy;
    }

    pub fn bottom(c: u21): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.bottom = c;
        return copy;
    }

    pub fn removeMain(): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.main = null;
        return copy;
    }

    pub fn removeIntersection(): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.intersection = null;
        return copy;
    }

    pub fn removeTop(): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.top = null;
        return copy;
    }

    pub fn removeBottom(): VerticalLine {
        let copy = copyStruct(VerticalLine, _);
        copy.inner.bottom = null;
        return copy;
    }

    pub fn intoInner(): VerticalLineChar {
        return _.inner;
    }
}

/// Complete table border style with all 13 upstream presets and fluent customization methods.
/// Mirrors `tabled::settings::Style`.
pub struct Style {
    pub borders: BordersChar = BordersChar.empty(),
    pub horizontals: [MAX_STYLE_LINES]IndexedHorizontalLine = undefined,
    pub horizontals_len: usize = 0,
    pub verticals: [MAX_STYLE_LINES]IndexedVerticalLine = undefined,
    pub verticals_len: usize = 0,

    static fn makeStyle(
        t_line: HorizontalLineChar,
        b_line: HorizontalLineChar,
        h_line: HorizontalLineChar,
        l_ch: u21?,
        r_ch: u21?,
        v_ch: u21?,
    ): Style {
        let b = BordersChar {
            .top = t_line.main,
            .top_left = t_line.left,
            .top_right = t_line.right,
            .top_intersection = t_line.intersection,
            .bottom = b_line.main,
            .bottom_left = b_line.left,
            .bottom_right = b_line.right,
            .bottom_intersection = b_line.intersection,
            .horizontal = h_line.main,
            .left_intersection = h_line.left,
            .right_intersection = h_line.right,
            .intersection = h_line.intersection,
            .left = l_ch,
            .right = r_ch,
            .vertical = v_ch,
        };
        let s = Style {
            .borders = b,
            .horizontals = undefined,
            .horizontals_len = 0,
            .verticals = undefined,
            .verticals_len = 0,
        };
        return s;
    }

    // ---- All 13 Upstream Presets ----

    /// Empty style with no borders at all.
    pub static fn empty(): Style {
        return Style {
            .borders = BordersChar.empty(),
            .horizontals = undefined,
            .horizontals_len = 0,
            .verticals = undefined,
            .verticals_len = 0,
        };
    }

    /// Blank style: no borders except a single space `' '` vertical column separator.
    pub static fn blank(): Style {
        return makeStyle(
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            null,
            null,
            ' ',
        );
    }

    /// Classic ASCII box style (`+`, `-`, `|`).
    pub static fn ascii(): Style {
        return makeStyle(
            HorizontalLineChar.full('-', '+', '+', '+'),
            HorizontalLineChar.full('-', '+', '+', '+'),
            HorizontalLineChar.full('-', '+', '+', '+'),
            '|',
            '|',
            '|',
        );
    }

    /// PostgreSQL `psql` style: vertical `|` separators and a single header separator `----+----`.
    pub static fn psql(): Style {
        let s = makeStyle(
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            null,
            null,
            '|',
        );
        return s.withHorizontalLine(1, HorizontalLineChar.init('-', '+', null, null));
    }

    /// GitHub-flavored Markdown pipe table style.
    pub static fn markdown(): Style {
        let s = makeStyle(
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            HorizontalLineChar.empty(),
            '|',
            '|',
            '|',
        );
        return s.withHorizontalLine(1, HorizontalLineChar.full('-', '|', '|', '|'));
    }

    /// UTF-8 single-line box-drawing style (`┌─┬─┐`, `├─┼─┤`, `└─┴─┘`).
    pub static fn modern(): Style {
        return makeStyle(
            HorizontalLineChar.full('─', '┬', '┌', '┐'),
            HorizontalLineChar.full('─', '┴', '└', '┘'),
            HorizontalLineChar.full('─', '┼', '├', '┤'),
            '│',
            '│',
            '│',
        );
    }

    /// UTF-8 modern style without inner horizontal lines except below the header.
    pub static fn sharp(): Style {
        let s = makeStyle(
            HorizontalLineChar.full('─', '┬', '┌', '┐'),
            HorizontalLineChar.full('─', '┴', '└', '┘'),
            HorizontalLineChar.empty(),
            '│',
            '│',
            '│',
        );
        return s.withHorizontalLine(1, HorizontalLineChar.full('─', '┼', '├', '┤'));
    }

    /// UTF-8 sharp style with rounded corners (`╭`, `╮`, `╰`, `╯`).
    pub static fn rounded(): Style {
        let s = makeStyle(
            HorizontalLineChar.full('─', '┬', '╭', '╮'),
            HorizontalLineChar.full('─', '┴', '╰', '╯'),
            HorizontalLineChar.empty(),
            '│',
            '│',
            '│',
        );
        return s.withHorizontalLine(1, HorizontalLineChar.full('─', '┼', '├', '┤'));
    }

    /// UTF-8 modern style with rounded corners and inner horizontal lines.
    pub static fn modernRounded(): Style {
        return makeStyle(
            HorizontalLineChar.full('─', '┬', '╭', '╮'),
            HorizontalLineChar.full('─', '┴', '╰', '╯'),
            HorizontalLineChar.full('─', '┼', '├', '┤'),
            '│',
            '│',
            '│',
        );
    }

    /// UTF-8 double-line box-drawing style (`╔═╦═╗`, `╠═╬═╣`, `╚═╩═╝`).
    pub static fn extended(): Style {
        return makeStyle(
            HorizontalLineChar.full('═', '╦', '╔', '╗'),
            HorizontalLineChar.full('═', '╩', '╚', '╝'),
            HorizontalLineChar.full('═', '╬', '╠', '╣'),
            '║',
            '║',
            '║',
        );
    }

    /// Dotted style using `.` and `:`.
    pub static fn dots(): Style {
        return makeStyle(
            HorizontalLineChar.full('.', '.', '.', '.'),
            HorizontalLineChar.full('.', ':', ':', ':'),
            HorizontalLineChar.full('.', ':', ':', ':'),
            ':',
            ':',
            ':',
        );
    }

    /// ReStructuredText simple table style (`=== ===`).
    pub static fn reStructuredText(): Style {
        let s = makeStyle(
            HorizontalLineChar.init('=', ' ', null, null),
            HorizontalLineChar.init('=', ' ', null, null),
            HorizontalLineChar.empty(),
            null,
            null,
            ' ',
        );
        return s.withHorizontalLine(1, HorizontalLineChar.init('=', ' ', null, null));
    }

    /// ASCII rounded style (`.` top corners, `'` bottom corners, no inner horizontals).
    pub static fn asciiRounded(): Style {
        return makeStyle(
            HorizontalLineChar.full('-', '-', '.', '.'),
            HorizontalLineChar.full('-', '-', '\'', '\''),
            HorizontalLineChar.empty(),
            '|',
            '|',
            '|',
        );
    }

    // ---- Fluent Modifiers ----

    pub fn top(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top = c;
        return copy;
    }

    pub fn bottom(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom = c;
        return copy;
    }

    pub fn left(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.left = c;
        return copy;
    }

    pub fn right(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.right = c;
        return copy;
    }

    pub fn horizontal(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.horizontal = c;
        return copy;
    }

    pub fn vertical(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.vertical = c;
        return copy;
    }

    pub fn cornerTopLeft(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top_left = c;
        return copy;
    }

    pub fn cornerTopRight(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top_right = c;
        return copy;
    }

    pub fn cornerBottomLeft(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom_left = c;
        return copy;
    }

    pub fn cornerBottomRight(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom_right = c;
        return copy;
    }

    pub fn intersectionTop(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top_intersection = c;
        return copy;
    }

    pub fn intersectionBottom(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom_intersection = c;
        return copy;
    }

    pub fn intersectionLeft(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.left_intersection = c;
        return copy;
    }

    pub fn intersectionRight(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.right_intersection = c;
        return copy;
    }

    pub fn intersection(c: u21): Style {
        let copy = copyStruct(Style, _);
        copy.borders.intersection = c;
        return copy;
    }

    pub fn lineTop(line: HorizontalLine): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top = line.inner.main;
        copy.borders.top_intersection = line.inner.intersection;
        copy.borders.top_left = line.inner.left;
        copy.borders.top_right = line.inner.right;
        return copy;
    }

    pub fn lineBottom(line: HorizontalLine): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom = line.inner.main;
        copy.borders.bottom_intersection = line.inner.intersection;
        copy.borders.bottom_left = line.inner.left;
        copy.borders.bottom_right = line.inner.right;
        return copy;
    }

    pub fn lineHorizontal(line: HorizontalLine): Style {
        let copy = copyStruct(Style, _);
        copy.borders.horizontal = line.inner.main;
        copy.borders.intersection = line.inner.intersection;
        copy.borders.left_intersection = line.inner.left;
        copy.borders.right_intersection = line.inner.right;
        return copy;
    }

    pub fn lineVertical(line: VerticalLine): Style {
        let copy = copyStruct(Style, _);
        copy.borders.vertical = line.inner.main;
        copy.borders.intersection = line.inner.intersection;
        copy.borders.top_intersection = line.inner.top;
        copy.borders.bottom_intersection = line.inner.bottom;
        return copy;
    }

    pub fn withHorizontalLine(index: usize, line: HorizontalLineChar): Style {
        let copy = copyStruct(Style, _);
        if (copy.horizontals_len < MAX_STYLE_LINES) {
            copy.horizontals[copy.horizontals_len] = IndexedHorizontalLine {
                .index = index,
                .line = line,
            };
            copy.horizontals_len += 1;
        }
        return copy;
    }

    pub fn withVerticalLine(index: usize, line: VerticalLineChar): Style {
        let copy = copyStruct(Style, _);
        if (copy.verticals_len < MAX_STYLE_LINES) {
            copy.verticals[copy.verticals_len] = IndexedVerticalLine {
                .index = index,
                .line = line,
            };
            copy.verticals_len += 1;
        }
        return copy;
    }

    pub fn removeTop(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.top = null;
        copy.borders.top_left = null;
        copy.borders.top_right = null;
        copy.borders.top_intersection = null;
        return copy;
    }

    pub fn removeBottom(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.bottom = null;
        copy.borders.bottom_left = null;
        copy.borders.bottom_right = null;
        copy.borders.bottom_intersection = null;
        return copy;
    }

    pub fn removeLeft(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.left = null;
        copy.borders.top_left = null;
        copy.borders.bottom_left = null;
        copy.borders.left_intersection = null;
        return copy;
    }

    pub fn removeRight(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.right = null;
        copy.borders.top_right = null;
        copy.borders.bottom_right = null;
        copy.borders.right_intersection = null;
        return copy;
    }

    pub fn removeHorizontal(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.horizontal = null;
        copy.borders.left_intersection = null;
        copy.borders.right_intersection = null;
        copy.borders.intersection = null;
        copy.horizontals_len = 0;
        return copy;
    }

    pub fn removeVertical(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.vertical = null;
        copy.borders.top_intersection = null;
        copy.borders.bottom_intersection = null;
        copy.borders.intersection = null;
        copy.verticals_len = 0;
        return copy;
    }

    pub fn removeFrame(): Style {
        return _.removeTop().removeBottom().removeLeft().removeRight();
    }

    pub fn removeIntersection(): Style {
        let copy = copyStruct(Style, _);
        copy.borders.intersection = null;
        return copy;
    }

    pub fn getBorders(): BordersChar {
        return _.borders;
    }

    /// Applies this `Style` to a `SpannedConfig`, clearing previous border overrides first.
    pub fn applyToSpanned(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        cfg.removeBorders();
        cfg.setBorders(_.borders);

        let i: usize = 0;
        while (i < _.horizontals_len) {
            defer i += 1;
            const entry = _.horizontals[i];
            try cfg.insertHorizontalLine(alloc, entry.index, entry.line);
        }

        i = 0;
        while (i < _.verticals_len) {
            defer i += 1;
            const entry = _.verticals[i];
            try cfg.insertVerticalLine(alloc, entry.index, entry.line);
        }
    }

    /// Applies this `Style` to a `ColoredConfig`.
    pub fn apply(alloc: std.mem.Allocator, cfg: *ColoredConfig): !void {
        try _.applyToSpanned(alloc, cfg.asSpannedMut());
    }
}

/// Mutable runtime border style representation.
/// Mirrors `tabled::settings::style::RawStyle`.
pub struct RawStyle {
    pub borders: BordersChar = BordersChar.empty(),
    pub horizontals: ManagedAutoMap<usize, HorizontalLineChar>? = null,
    pub verticals: ManagedAutoMap<usize, VerticalLineChar>? = null,

    pub static fn init(): RawStyle {
        return RawStyle {};
    }

    fn ensureHorizontals(*_, alloc: std.mem.Allocator): *ManagedAutoMap<usize, HorizontalLineChar> {
        if (_.horizontals == null) {
            _.horizontals = ManagedAutoMap<usize, HorizontalLineChar>.init(alloc);
        }
        return &_.horizontals.?;
    }

    fn ensureVerticals(*_, alloc: std.mem.Allocator): *ManagedAutoMap<usize, VerticalLineChar> {
        if (_.verticals == null) {
            _.verticals = ManagedAutoMap<usize, VerticalLineChar>.init(alloc);
        }
        return &_.verticals.?;
    }

    pub static fn fromStyle(alloc: std.mem.Allocator, style: Style): !RawStyle {
        let raw = RawStyle {
            .borders = style.borders,
        };
        errdefer raw.deinit(alloc);

        let i: usize = 0;
        while (i < style.horizontals_len) {
            defer i += 1;
            try raw.ensureHorizontals(alloc).put(style.horizontals[i].index, style.horizontals[i].line);
        }
        i = 0;
        while (i < style.verticals_len) {
            defer i += 1;
            try raw.ensureVerticals(alloc).put(style.verticals[i].index, style.verticals[i].line);
        }
        return raw;
    }

    pub static fn fromBorders(borders: BordersChar): RawStyle {
        return RawStyle { .borders = borders };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.horizontals != null) {
            _.horizontals.?.deinit();
            _.horizontals = null;
        }
        if (_.verticals != null) {
            _.verticals.?.deinit();
            _.verticals = null;
        }
    }

    pub fn setTop(*_, c: u21?) {
        _.borders.top = c;
    }

    pub fn setBottom(*_, c: u21?) {
        _.borders.bottom = c;
    }

    pub fn setLeft(*_, c: u21?) {
        _.borders.left = c;
    }

    pub fn setRight(*_, c: u21?) {
        _.borders.right = c;
    }

    pub fn setHorizontal(*_, c: u21?) {
        _.borders.horizontal = c;
    }

    pub fn setVertical(*_, c: u21?) {
        _.borders.vertical = c;
    }

    pub fn setIntersection(*_, c: u21?) {
        _.borders.intersection = c;
    }

    pub fn setHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, line: HorizontalLineChar): !void {
        try _.ensureHorizontals(alloc).put(row, line);
    }

    pub fn setVerticalLine(*_, alloc: std.mem.Allocator, col: usize, line: VerticalLineChar): !void {
        try _.ensureVerticals(alloc).put(col, line);
    }

    pub fn removeHorizontals(*_) {
        if (_.horizontals != null) {
            _.horizontals.?.clearRetainingCapacity();
        }
    }

    pub fn removeVerticals(*_) {
        if (_.verticals != null) {
            _.verticals.?.clearRetainingCapacity();
        }
    }

    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        cfg.removeBorders();
        cfg.setBorders(_.borders);

        if (hs := _.horizontals) {
            let slot: usize = 0;
            while (slot < hs.slotCount()) {
                defer slot += 1;
                if (hs.isOccupied(slot)) {
                    try cfg.insertHorizontalLine(alloc, hs.keyAt(slot), hs.valueAt(slot));
                }
            }
        }

        if (vs := _.verticals) {
            let slot: usize = 0;
            while (slot < vs.slotCount()) {
                defer slot += 1;
                if (vs.isOccupied(slot)) {
                    try cfg.insertVerticalLine(alloc, vs.keyAt(slot), vs.valueAt(slot));
                }
            }
        }
    }
}

/// Cell-level border configuration (characters + optional ANSI border colors).
/// Mirrors `tabled::settings::style::Border`.
pub struct TableBorder {
    pub chars: BorderChar = BorderChar.empty(),
    pub colors: BorderAnsiBuf = BorderAnsiBuf.empty(),
    pub has_colors: bool = false,

    pub static fn empty(): TableBorder {
        return TableBorder {};
    }

    pub static fn filled(c: u21): TableBorder {
        return TableBorder {
            .chars = BorderChar.filled(c),
        };
    }

    pub static fn full(
        t: u21,
        b: u21,
        l: u21,
        r: u21,
        tl: u21,
        tr: u21,
        bl: u21,
        br: u21,
    ): TableBorder {
        return TableBorder {
            .chars = BorderChar.full(t, b, l, r, tl, tr, bl, br),
        };
    }

    pub static fn inherit(style: Style): TableBorder {
        return TableBorder {
            .chars = BorderChar.init(
                style.borders.top,
                style.borders.bottom,
                style.borders.left,
                style.borders.right,
                style.borders.top_left,
                style.borders.top_right,
                style.borders.bottom_left,
                style.borders.bottom_right,
            ),
        };
    }

    pub fn top(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.top = c;
        return copy;
    }

    pub fn bottom(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.bottom = c;
        return copy;
    }

    pub fn left(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.left = c;
        return copy;
    }

    pub fn right(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.right = c;
        return copy;
    }

    pub fn cornerTopLeft(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.left_top_corner = c;
        return copy;
    }

    pub fn cornerTopRight(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.right_top_corner = c;
        return copy;
    }

    pub fn cornerBottomLeft(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.left_bottom_corner = c;
        return copy;
    }

    pub fn cornerBottomRight(c: u21): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.chars.right_bottom_corner = c;
        return copy;
    }

    pub fn color(border_colors: BorderAnsiBuf): TableBorder {
        let copy = copyStruct(TableBorder, _);
        copy.colors = border_colors;
        copy.has_colors = true;
        return copy;
    }

    pub fn applyCell(alloc: std.mem.Allocator, cfg: *SpannedConfig, pos: Position): !void {
        try cfg.setBorder(alloc, pos, _.chars);
        if (_.has_colors) {
            try cfg.setBorderColor(alloc, pos, _.colors);
        }
    }
}

/// Orientation for `LineChar` and `LineText`.
pub enum LineOrientation {
    Horizontal,
    Vertical,
}

/// Overrides a single character at a specific offset on a horizontal or vertical border line.
/// Mirrors `tabled::settings::style::LineChar`.
pub struct LineChar {
    pub c: u21,
    pub offset: Offset,
    pub orientation: LineOrientation,
    pub line: usize,
    pub column: usize = 0,

    pub static fn horizontal(c: u21, row: usize, offset: Offset): LineChar {
        return LineChar {
            .c = c,
            .offset = offset,
            .orientation = .Horizontal,
            .line = row,
            .column = 0,
        };
    }

    pub static fn vertical(c: u21, col: usize, offset: Offset): LineChar {
        return LineChar {
            .c = c,
            .offset = offset,
            .orientation = .Vertical,
            .line = 0,
            .column = col,
        };
    }

    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        switch (_.orientation) {
            .Horizontal => {
                try cfg.setHorizontalChar(alloc, Position.init(_.line, _.column), _.offset, _.c);
            },
            .Vertical => {
                try cfg.setVerticalChar(alloc, Position.init(_.line, _.column), _.offset, _.c);
            },
        }
    }
}

/// Writes a text string directly onto a horizontal or vertical border line starting at `offset`.
/// Mirrors `tabled::settings::style::LineText`.
pub struct LineText {
    pub text: []const u8,
    pub line: usize,
    pub offset: Offset = Offset.start(0),
    pub orientation: LineOrientation = .Horizontal,
    pub color: ANSIBuf? = null,

    pub static fn horizontal(text: []const u8, row: usize): LineText {
        return LineText {
            .text = text,
            .line = row,
            .offset = Offset.start(0),
            .orientation = .Horizontal,
        };
    }

    pub static fn vertical(text: []const u8, col: usize): LineText {
        return LineText {
            .text = text,
            .line = col,
            .offset = Offset.start(0),
            .orientation = .Vertical,
        };
    }

    pub fn withOffset(offset: Offset): LineText {
        let copy = copyStruct(LineText, _);
        copy.offset = offset;
        return copy;
    }

    pub fn withColor(color: ANSIBuf): LineText {
        let copy = copyStruct(LineText, _);
        copy.color = color;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        let idx: usize = 0;
        let char_pos: usize = 0;
        const base_off: usize = switch (_.offset) {
            .Start => |n| n,
            .End => |n| n,
        };
        const is_end = switch (_.offset) {
            .End => true,
            .Start => false,
        };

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

            const off = if (is_end)
                Offset.end(base_off + char_pos)
            else
                Offset.start(base_off + char_pos);

            switch (_.orientation) {
                .Horizontal => {
                    const pos = Position.init(_.line, 0);
                    try cfg.setHorizontalChar(alloc, pos, off, decoded.cp);
                    if (clr := _.color) {
                        try cfg.setHorizontalCharColor(alloc, pos, off, clr);
                    }
                },
                .Vertical => {
                    const pos = Position.init(0, _.line);
                    try cfg.setVerticalChar(alloc, pos, off, decoded.cp);
                    if (clr := _.color) {
                        try cfg.setVerticalCharColor(alloc, pos, off, clr);
                    }
                },
            }
            const cw = getCharWidth(decoded.cp);
            char_pos += if (cw == 0) 1 else cw;
        }
    }
}

/// Automatically adjusts border intersection characters (`┬`, `┴`, `├`, `┤`, `┼`) around
/// column spans and row spans so box-drawing lines remain visually unbroken.
/// Mirrors `tabled::settings::themes::BorderCorrection`.
pub struct BorderSpanCorrection {
    pub static fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig, count_rows: usize, count_cols: usize): !void {
        if (!cfg.hasColumnSpans() && !cfg.hasRowSpans()) return;
        const shape = GridShape.init(count_rows, count_cols);
        const borders = cfg.getBorders();

        // Correct intersections along column spans
        let cs: usize = 0;
        while (cs < cfg.span_columns.slotCount()) : (cs += 1) {
            if (!cfg.span_columns.isOccupied(cs)) continue;
            const pos = cfg.span_columns.keyAt(cs);
            const span = cfg.span_columns.valueAt(cs);
            if (span <= 1) continue;

            let c: usize = pos.col + 1;
            const end_c = if (pos.col + span > count_cols) count_cols else pos.col + span;
            while (c < end_c) {
                defer c += 1;
                // Top intersection of spanned cell becomes horizontal or bottom-T depending on row above
                const has_above_v = pos.row > 0 && cfg.isCellVisible(Position.init(pos.row - 1, c));
                let b = cfg.getBorder(Position.init(pos.row, c), shape);
                if (pos.row == 0) {
                    b.left_top_corner = borders.top;
                } else if (has_above_v) {
                    b.left_top_corner = borders.bottom_intersection;
                } else {
                    b.left_top_corner = borders.horizontal;
                }
                if (pos.row + 1 >= count_rows) {
                    b.left_bottom_corner = borders.bottom;
                } else {
                    b.left_bottom_corner = borders.top_intersection;
                }
                try cfg.setBorder(alloc, Position.init(pos.row, c), b);
            }
        }

        // Correct intersections along row spans
        let rs: usize = 0;
        while (rs < cfg.span_rows.slotCount()) : (rs += 1) {
            if (!cfg.span_rows.isOccupied(rs)) continue;
            const pos = cfg.span_rows.keyAt(rs);
            const span = cfg.span_rows.valueAt(rs);
            if (span <= 1) continue;

            let r: usize = pos.row + 1;
            const end_r = if (pos.row + span > count_rows) count_rows else pos.row + span;
            while (r < end_r) {
                defer r += 1;
                let b = cfg.getBorder(Position.init(r, pos.col), shape);
                if (pos.col == 0) {
                    b.left_top_corner = borders.left;
                } else {
                    b.left_top_corner = borders.right_intersection;
                }
                if (pos.col + 1 >= count_cols) {
                    b.right_top_corner = borders.right;
                } else {
                    b.right_top_corner = borders.left_intersection;
                }
                try cfg.setBorder(alloc, Position.init(r, pos.col), b);
            }
        }
    }
}
