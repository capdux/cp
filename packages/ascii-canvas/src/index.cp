// Source: crates.io/ascii-canvas@4.0.0 (https://github.com/lalrpop/ascii-canvas, Apache-2.0/MIT) | Upstream LOC: 586 -> CP LOC: 649 (110.8%)
// 1:1 port of Rust `ascii-canvas` v4.0.0 (`lib.rs`, `row.rs`, `style.rs`).

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Terminal color enumeration mirroring `term::color`.
pub enum TermColor: u8 {
    Black,
    Blue,
    BrightBlack,
    BrightBlue,
    BrightCyan,
    BrightGreen,
    BrightMagenta,
    BrightRed,
    BrightWhite,
    BrightYellow,
    Cyan,
    Green,
    Magenta,
    Red,
    White,
    Yellow,
}

/// Terminal attribute enumeration mirroring `term::Attr`.
pub enum TermAttr: u8 {
    Bold,
    Dim,
    Italic,
    Underline,
    Blink,
    Standout,
    Reverse,
    Secure,
}

const FG_CODES: [16][]const u8 = .{
    "\x1b[30m", "\x1b[34m", "\x1b[90m", "\x1b[94m",
    "\x1b[96m", "\x1b[92m", "\x1b[95m", "\x1b[91m",
    "\x1b[97m", "\x1b[93m", "\x1b[36m", "\x1b[32m",
    "\x1b[35m", "\x1b[31m", "\x1b[37m", "\x1b[33m",
};

const BG_CODES: [16][]const u8 = .{
    "\x1b[40m", "\x1b[44m", "\x1b[100m", "\x1b[104m",
    "\x1b[106m", "\x1b[102m", "\x1b[105m", "\x1b[101m",
    "\x1b[107m", "\x1b[103m", "\x1b[46m", "\x1b[42m",
    "\x1b[45m", "\x1b[41m", "\x1b[47m", "\x1b[43m",
};

const ATTR_CODES: [8][]const u8 = .{
    "\x1b[1m", "\x1b[2m", "\x1b[3m", "\x1b[4m",
    "\x1b[5m", "\x1b[7m", "\x1b[7m", "\x1b[8m",
};

pub fn ansiFgCode(color: TermColor): []const u8 {
    return FG_CODES[@intFromEnum(color)];
}

pub fn ansiBgCode(color: TermColor): []const u8 {
    return BG_CODES[@intFromEnum(color)];
}

pub fn ansiAttrCode(a: TermAttr): []const u8 {
    return ATTR_CODES[@intFromEnum(a)];
}

/// In-memory ANSI terminal buffer implementing `term::Terminal` semantics.
pub struct AnsiTerminal {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    color_enabled: bool,
    attr_enabled: bool,

    pub static fn new(allocator: std.mem.Allocator): AnsiTerminal {
        return AnsiTerminal {
            allocator: allocator,
            buf: .empty,
            color_enabled: true,
            attr_enabled: true,
        };
    }

    pub static fn plain(allocator: std.mem.Allocator): AnsiTerminal {
        return AnsiTerminal {
            allocator: allocator,
            buf: .empty,
            color_enabled: false,
            attr_enabled: false,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn supportsColor(): bool {
        return _.color_enabled;
    }

    pub fn supportsAttr(a: TermAttr): bool {
        * = a;
        return _.attr_enabled;
    }

    pub fn reset(*_): !void {
        if (_.color_enabled || _.attr_enabled) {
            try _.buf.appendSlice(_.allocator, "\x1b[0m");
        }
    }

    pub fn fg(*_, color: TermColor): !void {
        if (_.color_enabled) {
            try _.buf.appendSlice(_.allocator, ansiFgCode(color));
        }
    }

    pub fn bg(*_, color: TermColor): !void {
        if (_.color_enabled) {
            try _.buf.appendSlice(_.allocator, ansiBgCode(color));
        }
    }

    pub fn attr(*_, a: TermAttr): !void {
        if (_.attr_enabled) {
            try _.buf.appendSlice(_.allocator, ansiAttrCode(a));
        }
    }

    pub fn writeStr(*_, text: []const u8): !void {
        try _.buf.appendSlice(_.allocator, text);
    }

    pub fn writeCodepoint(*_, cp: u21): !void {
        let tmp: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &tmp) catch 0;
        if (n > 0) {
            try _.buf.appendSlice(_.allocator, tmp[0..n]);
        }
    }

    pub fn writeln(*_): !void {
        try _.buf.append(_.allocator, '\n');
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }
}

/// Bitflag representation of terminal styles.
pub struct Style {
    pub bits: u64,

    pub static fn new(): Style {
        return Style { bits: 0 };
    }

    pub static fn default(): Style {
        return Style { bits: 0 };
    }

    pub fn with(other_style: Style): Style {
        return Style { bits: _.bits | other_style.bits };
    }

    pub fn contains(other_style: Style): bool {
        return (_.bits & other_style.bits) == other_style.bits;
    }

    pub fn eq(other_style: Style): bool {
        return _.bits == other_style.bits;
    }

    pub fn apply(out_term: *AnsiTerminal): !void {
        try out_term.reset();
        if (out_term.supportsColor()) {
            let i: u6 = 0;
            while (i < 16) {
                if ((_.bits & (@as(u64, 1) << i)) != 0) {
                    try out_term.fg(@enumFromInt(@as(u8, i)));
                }
                i += 1;
            }
            i = 0;
            while (i < 16) {
                if ((_.bits & (@as(u64, 1) << (i + 16))) != 0) {
                    try out_term.bg(@enumFromInt(@as(u8, i)));
                }
                i += 1;
            }
        }
        let j: u6 = 0;
        while (j < 8) {
            const a: TermAttr = @enumFromInt(@as(u8, j));
            if ((_.bits & (@as(u64, 1) << (j + 32))) != 0 && out_term.supportsAttr(a)) {
                try out_term.attr(a);
            }
            j += 1;
        }
    }
}

pub const DEFAULT: Style = Style { bits: 0 };

pub const FG_BLACK: Style = Style { bits: 1 << 0 };
pub const FG_BLUE: Style = Style { bits: 1 << 1 };
pub const FG_BRIGHT_BLACK: Style = Style { bits: 1 << 2 };
pub const FG_BRIGHT_BLUE: Style = Style { bits: 1 << 3 };
pub const FG_BRIGHT_CYAN: Style = Style { bits: 1 << 4 };
pub const FG_BRIGHT_GREEN: Style = Style { bits: 1 << 5 };
pub const FG_BRIGHT_MAGENTA: Style = Style { bits: 1 << 6 };
pub const FG_BRIGHT_RED: Style = Style { bits: 1 << 7 };
pub const FG_BRIGHT_WHITE: Style = Style { bits: 1 << 8 };
pub const FG_BRIGHT_YELLOW: Style = Style { bits: 1 << 9 };
pub const FG_CYAN: Style = Style { bits: 1 << 10 };
pub const FG_GREEN: Style = Style { bits: 1 << 11 };
pub const FG_MAGENTA: Style = Style { bits: 1 << 12 };
pub const FG_RED: Style = Style { bits: 1 << 13 };
pub const FG_WHITE: Style = Style { bits: 1 << 14 };
pub const FG_YELLOW: Style = Style { bits: 1 << 15 };

pub const BG_BLACK: Style = Style { bits: 1 << 16 };
pub const BG_BLUE: Style = Style { bits: 1 << 17 };
pub const BG_BRIGHT_BLACK: Style = Style { bits: 1 << 18 };
pub const BG_BRIGHT_BLUE: Style = Style { bits: 1 << 19 };
pub const BG_BRIGHT_CYAN: Style = Style { bits: 1 << 20 };
pub const BG_BRIGHT_GREEN: Style = Style { bits: 1 << 21 };
pub const BG_BRIGHT_MAGENTA: Style = Style { bits: 1 << 22 };
pub const BG_BRIGHT_RED: Style = Style { bits: 1 << 23 };
pub const BG_BRIGHT_WHITE: Style = Style { bits: 1 << 24 };
pub const BG_BRIGHT_YELLOW: Style = Style { bits: 1 << 25 };
pub const BG_CYAN: Style = Style { bits: 1 << 26 };
pub const BG_GREEN: Style = Style { bits: 1 << 27 };
pub const BG_MAGENTA: Style = Style { bits: 1 << 28 };
pub const BG_RED: Style = Style { bits: 1 << 29 };
pub const BG_WHITE: Style = Style { bits: 1 << 30 };
pub const BG_YELLOW: Style = Style { bits: 1 << 31 };

pub const BOLD: Style = Style { bits: 1 << 32 };
pub const DIM: Style = Style { bits: 1 << 33 };
pub const ITALIC: Style = Style { bits: 1 << 34 };
pub const UNDERLINE: Style = Style { bits: 1 << 35 };
pub const BLINK: Style = Style { bits: 1 << 36 };
pub const STANDOUT: Style = Style { bits: 1 << 37 };
pub const REVERSE: Style = Style { bits: 1 << 38 };
pub const SECURE: Style = Style { bits: 1 << 39 };

/// Stateful cursor tracking active terminal style to avoid redundant SGR resets.
pub struct StyleCursor {
    current_style: Style,
    out_term: *AnsiTerminal,

    pub static fn new(out_term: *AnsiTerminal): !StyleCursor {
        const cur = Style.default();
        try cur.apply(out_term);
        return StyleCursor { current_style: cur, out_term: out_term };
    }

    pub fn terminal(): *AnsiTerminal {
        return _.out_term;
    }

    pub fn setStyle(*_, next_style: Style): !void {
        if (!next_style.eq(_.current_style)) {
            try next_style.apply(_.out_term);
            _.current_style = next_style;
        }
    }
}

pub const UP: u8 = 0b0001;
pub const DOWN: u8 = 0b0010;
pub const LEFT: u8 = 0b0100;
pub const RIGHT: u8 = 0b1000;

const BOX_CHARS: [16]u21 = .{
    ' ',    0x2575, 0x2577, 0x2502,
    0x2576, 0x2518, 0x2510, 0x2524,
    0x2574, 0x2514, 0x250C, 0x251C,
    0x2500, 0x2534, 0x252C, 0x253C,
};

pub fn boxCharForDirs(dirs: u8): u21 {
    return BOX_CHARS[@as(usize, dirs & 0x0F)];
}

pub fn dirsForBoxChar(ch: u21): u8? {
    let i: u8 = 0;
    while (i < 16) {
        if (BOX_CHARS[i] == ch) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn addDirs(old_ch: u21, new_dirs: u8): u21 {
    return boxCharForDirs((dirsForBoxChar(old_ch) ?? 0) | new_dirs);
}

/// Half-open index range `[start, end)`.
pub struct Range {
    pub start: usize,
    pub end: usize,

    pub static fn new(start: usize, end: usize): Range {
        return Range { start: start, end: end };
    }

    pub fn len(): usize {
        return if (_.end <= _.start) 0 else _.end - _.start;
    }
}

/// 2D grid coordinate `(row, column)`.
pub struct Point {
    pub row: usize,
    pub column: usize,

    pub static fn new(row: usize, column: usize): Point {
        return Point { row: row, column: column };
    }
}

/// A rendered row of characters and per-character styles (`row.rs`).
pub struct Row {
    allocator: std.mem.Allocator,
    chars: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),

    pub static fn new(allocator: std.mem.Allocator, chars: []const u21, styles: []const Style): !Row {
        let ch_list = std.ArrayListUnmanaged(u21).empty;
        let st_list = std.ArrayListUnmanaged(Style).empty;
        const count = @min(chars.len, styles.len);
        try ch_list.appendSlice(allocator, chars[0..count]);
        try st_list.appendSlice(allocator, styles[0..count]);
        return Row { allocator: allocator, chars: ch_list, styles: st_list };
    }

    pub fn deinit(*_) {
        _.chars.deinit(_.allocator);
        _.styles.deinit(_.allocator);
    }

    pub fn trimmedLen(): usize {
        let n = _.chars.items.len;
        while (n > 0 && (_.chars.items[n - 1] == ' ' || _.chars.items[n - 1] == '\t')) {
            n -= 1;
        }
        return n;
    }

    pub fn writeTo(out_term: *AnsiTerminal): !void {
        let cursor = try StyleCursor.new(out_term);
        const n = _.trimmedLen();
        let i: usize = 0;
        while (i < n) {
            try cursor.setStyle(_.styles.items[i]);
            try cursor.terminal().writeCodepoint(_.chars.items[i]);
            i += 1;
        }
    }

    pub fn toDisplayString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const n = _.trimmedLen();
        let i: usize = 0;
        while (i < n) {
            let tmp: [4]u8 = undefined;
            const len = std.unicode.utf8Encode(_.chars.items[i], &tmp) catch 0;
            if (len > 0) {
                try out.appendSlice(tmp[0..len]);
            }
            i += 1;
        }
        return out.toOwnedSlice();
    }

    pub fn toDebugString(allocator: std.mem.Allocator): ![]u8 {
        const inner = try _.toDisplayString(allocator);
        defer { unsafe { allocator.free(inner); } }
        return std.fmt.allocPrint(allocator, "\"{s}\"", .{inner});
    }
}

/// Fixed-width, auto-growing 2D canvas of Unicode characters and ANSI `Style`s.
pub struct AsciiCanvas {
    allocator: std.mem.Allocator,
    num_columns: usize,
    num_rows: usize,
    characters: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),

    pub static fn new(allocator: std.mem.Allocator, initial_rows: usize, initial_columns: usize): !AsciiCanvas {
        let chars = std.ArrayListUnmanaged(u21).empty;
        let styles = std.ArrayListUnmanaged(Style).empty;
        const total = initial_rows * initial_columns;
        try chars.appendNTimes(allocator, ' ', total);
        try styles.appendNTimes(allocator, Style.new(), total);
        return AsciiCanvas {
            allocator: allocator,
            num_columns: initial_columns,
            num_rows: initial_rows,
            characters: chars,
            styles: styles,
        };
    }

    pub fn deinit(*_) {
        _.characters.deinit(_.allocator);
        _.styles.deinit(_.allocator);
    }

    pub fn columns(): usize {
        return _.num_columns;
    }

    pub fn rows(): usize {
        return _.num_rows;
    }

    fn growRowsIfNeeded(*_, target_rows: usize): !void {
        if (target_rows > _.num_rows) {
            const new_cells = (target_rows - _.num_rows) * _.num_columns;
            try _.characters.appendNTimes(_.allocator, ' ', new_cells);
            try _.styles.appendNTimes(_.allocator, Style.new(), new_cells);
            _.num_rows = target_rows;
        }
    }

    fn cellIndex(*_, r: usize, c: usize): !usize {
        try _.growRowsIfNeeded(r + 1);
        return r * _.num_columns + c;
    }

    pub fn readChar(*_, row: usize, column: usize): !u21 {
        if (column >= _.num_columns) {
            return ' ';
        }
        return _.characters.items[try _.cellIndex(row, column)];
    }

    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        if (column >= _.num_columns) {
            return;
        }
        const idx = try _.cellIndex(row, column);
        _.characters.items[idx] = ch;
        _.styles.items[idx] = cell_style;
    }

    pub fn addBoxDirs(*_, row: usize, column: usize, dirs: u8): !void {
        try _.writeChar(row, column, addDirs(try _.readChar(row, column), dirs), Style.new());
    }

    pub fn drawVerticalLine(*_, row_range: Range, column: usize): !void {
        const count = row_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const dirs: u8 = if (idx == 0) DOWN else if (idx == count - 1) UP else (UP | DOWN);
            try _.addBoxDirs(row_range.start + idx, column, dirs);
            idx += 1;
        }
    }

    pub fn drawHorizontalLine(*_, row: usize, col_range: Range): !void {
        const count = col_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const dirs: u8 = if (idx == 0) RIGHT else if (idx == count - 1) LEFT else (LEFT | RIGHT);
            try _.addBoxDirs(row, col_range.start + idx, dirs);
            idx += 1;
        }
    }

    pub fn writeChars(*_, row: usize, column: usize, chars: []const u21, cell_style: Style): !void {
        let i: usize = 0;
        while (i < chars.len) {
            try _.writeChar(row, column + i, chars[i], cell_style);
            i += 1;
        }
    }

    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        let i: usize = 0;
        let col = column;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = @min(i + seq_len, text.len);
            const cp = std.unicode.utf8Decode(text[i..end]) catch @as(u21, text[i]);
            try _.writeChar(row, col, cp, cell_style);
            col += 1;
            i = end;
        }
    }

    pub fn shift(*_, row: usize, column: usize): ShiftedView {
        return ShiftedView.new(_, row, column);
    }

    pub fn styled(*_, extra_style: Style): StyleView {
        return StyleView.new(_, extra_style);
    }

    pub fn toStrings(allocator: std.mem.Allocator): ![]Row {
        let out = std.ArrayListUnmanaged(Row).empty;
        let r: usize = 0;
        while (r < _.num_rows) {
            const start = r * _.num_columns;
            try out.append(allocator, try Row.new(allocator, _.characters.items[start .. start + _.num_columns], _.styles.items[start .. start + _.num_columns]));
            r += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn writeTo(out_term: *AnsiTerminal): !void {
        const rendered = try _.toStrings(_.allocator);
        defer {
            for (r of rendered) {
                let m = r;
                m.deinit();
            }
            unsafe { _.allocator.free(rendered); }
        }
        for (r of rendered) {
            try r.writeTo(out_term);
            try out_term.writeln();
        }
    }
}

/// A view onto an `AsciiCanvas` offset by a fixed upper-left `Point`.
pub struct ShiftedView {
    base: *AsciiCanvas,
    upper_left: Point,
    lower_right: Point,
    extra_style: Style,

    pub static fn new(base: *AsciiCanvas, row: usize, column: usize): ShiftedView {
        const ul = Point { row: row, column: column };
        return ShiftedView {
            base: base,
            upper_left: ul,
            lower_right: ul,
            extra_style: Style.new(),
        };
    }

    pub fn close(): Point {
        return _.lower_right;
    }

    pub fn columns(): usize {
        if (_.upper_left.column >= _.base.columns()) {
            return 0;
        }
        return _.base.columns() - _.upper_left.column;
    }

    pub fn readChar(*_, row: usize, column: usize): !u21 {
        return _.base.readChar(_.upper_left.row + row, _.upper_left.column + column);
    }

    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        const r = _.upper_left.row + row;
        const c = _.upper_left.column + column;
        if (r > _.lower_right.row) {
            _.lower_right.row = r;
        }
        if (c > _.lower_right.column) {
            _.lower_right.column = c;
        }
        try _.base.writeChar(r, c, ch, cell_style.with(_.extra_style));
    }

    pub fn addBoxDirs(*_, row: usize, column: usize, dirs: u8): !void {
        try _.writeChar(row, column, addDirs(try _.readChar(row, column), dirs), Style.new());
    }

    pub fn drawVerticalLine(*_, row_range: Range, column: usize): !void {
        const count = row_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const dirs: u8 = if (idx == 0) DOWN else if (idx == count - 1) UP else (UP | DOWN);
            try _.addBoxDirs(row_range.start + idx, column, dirs);
            idx += 1;
        }
    }

    pub fn drawHorizontalLine(*_, row: usize, col_range: Range): !void {
        const count = col_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const dirs: u8 = if (idx == 0) RIGHT else if (idx == count - 1) LEFT else (LEFT | RIGHT);
            try _.addBoxDirs(row, col_range.start + idx, dirs);
            idx += 1;
        }
    }

    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        let i: usize = 0;
        let col = column;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = @min(i + seq_len, text.len);
            const cp = std.unicode.utf8Decode(text[i..end]) catch @as(u21, text[i]);
            try _.writeChar(row, col, cp, cell_style);
            col += 1;
            i = end;
        }
    }

    pub fn shift(*_, row: usize, column: usize): ShiftedView {
        return ShiftedView.new(_.base, _.upper_left.row + row, _.upper_left.column + column);
    }
}

/// A view onto an `AsciiCanvas` that applies an additional `Style` to all writes.
pub struct StyleView {
    base: *AsciiCanvas,
    extra_style: Style,

    pub static fn new(base: *AsciiCanvas, extra_style: Style): StyleView {
        return StyleView { base: base, extra_style: extra_style };
    }

    pub fn columns(): usize {
        return _.base.columns();
    }

    pub fn readChar(*_, row: usize, column: usize): !u21 {
        return _.base.readChar(row, column);
    }

    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        try _.base.writeChar(row, column, ch, cell_style.with(_.extra_style));
    }

    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        try _.base.writeStr(row, column, text, cell_style.with(_.extra_style));
    }

    pub fn styled(*_, more_style: Style): StyleView {
        return StyleView.new(_.base, _.extra_style.with(more_style));
    }
}
