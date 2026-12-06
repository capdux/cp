// Source: crates.io/ascii-canvas@4.0.0 (https://github.com/lalrpop/ascii-canvas, Apache-2.0/MIT) | Upstream LOC: 586 -> CP LOC: 882 (150.5%)
//
// An "ASCII Canvas" allows us to draw box-drawing lines and write styled text
// into a fixed-width, auto-growing canvas and emit it as plain text or ANSI
// terminal sequences.
//
// 1:1 port of Rust `ascii-canvas` v4.0.0 (`lib.rs`, `row.rs`, `style.rs`).

const std = @import("std");

// ============================================================================
// Style & Terminal Abstraction (`style.rs`)
// ============================================================================

/// Terminal color enumeration mirroring `term::color`.
pub enum TermColor {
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
pub enum TermAttr {
    Bold,
    Dim,
    Italic,
    Underline,
    Blink,
    Standout,
    Reverse,
    Secure,
}

/// Returns the ANSI SGR foreground color code string for `color`.
pub fn ansiFgCode(color: TermColor): []const u8 {
    return switch (color) {
        .Black => "\x1b[30m",
        .Red => "\x1b[31m",
        .Green => "\x1b[32m",
        .Yellow => "\x1b[33m",
        .Blue => "\x1b[34m",
        .Magenta => "\x1b[35m",
        .Cyan => "\x1b[36m",
        .White => "\x1b[37m",
        .BrightBlack => "\x1b[90m",
        .BrightRed => "\x1b[91m",
        .BrightGreen => "\x1b[92m",
        .BrightYellow => "\x1b[93m",
        .BrightBlue => "\x1b[94m",
        .BrightMagenta => "\x1b[95m",
        .BrightCyan => "\x1b[96m",
        .BrightWhite => "\x1b[97m",
    };
}

/// Returns the ANSI SGR background color code string for `color`.
pub fn ansiBgCode(color: TermColor): []const u8 {
    return switch (color) {
        .Black => "\x1b[40m",
        .Red => "\x1b[41m",
        .Green => "\x1b[42m",
        .Yellow => "\x1b[43m",
        .Blue => "\x1b[44m",
        .Magenta => "\x1b[45m",
        .Cyan => "\x1b[46m",
        .White => "\x1b[47m",
        .BrightBlack => "\x1b[100m",
        .BrightRed => "\x1b[101m",
        .BrightGreen => "\x1b[102m",
        .BrightYellow => "\x1b[103m",
        .BrightBlue => "\x1b[104m",
        .BrightMagenta => "\x1b[105m",
        .BrightCyan => "\x1b[106m",
        .BrightWhite => "\x1b[107m",
    };
}

/// Returns the ANSI SGR attribute code string for `a`.
pub fn ansiAttrCode(a: TermAttr): []const u8 {
    return switch (a) {
        .Bold => "\x1b[1m",
        .Dim => "\x1b[2m",
        .Italic => "\x1b[3m",
        .Underline => "\x1b[4m",
        .Blink => "\x1b[5m",
        .Standout => "\x1b[7m",
        .Reverse => "\x1b[7m",
        .Secure => "\x1b[8m",
    };
}

/// In-memory ANSI terminal buffer implementing `term::Terminal` semantics.
pub struct AnsiTerminal {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    color_enabled: bool,
    attr_enabled: bool,

    /// Creates a new `AnsiTerminal` with color and attribute support enabled.
    pub static fn new(allocator: std.mem.Allocator): AnsiTerminal {
        return AnsiTerminal {
            allocator: allocator,
            buf: std.ArrayListUnmanaged(u8).empty,
            color_enabled: true,
            attr_enabled: true,
        };
    }

    /// Creates a new plain-text terminal (no ANSI color/attribute escapes).
    pub static fn plain(allocator: std.mem.Allocator): AnsiTerminal {
        return AnsiTerminal {
            allocator: allocator,
            buf: std.ArrayListUnmanaged(u8).empty,
            color_enabled: false,
            attr_enabled: false,
        };
    }

    /// Releases the internal buffer memory.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Returns whether this terminal supports ANSI colors.
    pub fn supportsColor(): bool {
        return _.color_enabled;
    }

    /// Returns whether this terminal supports the given attribute.
    pub fn supportsAttr(a: TermAttr): bool {
        * = a;
        return _.attr_enabled;
    }

    /// Resets terminal styling (`\x1b[0m` when color/attr is enabled).
    pub fn reset(*_): !void {
        if (_.color_enabled || _.attr_enabled) {
            try _.buf.appendSlice(_.allocator, "\x1b[0m");
        }
    }

    /// Applies a foreground color.
    pub fn fg(*_, color: TermColor): !void {
        if (_.color_enabled) {
            try _.buf.appendSlice(_.allocator, ansiFgCode(color));
        }
    }

    /// Applies a background color.
    pub fn bg(*_, color: TermColor): !void {
        if (_.color_enabled) {
            try _.buf.appendSlice(_.allocator, ansiBgCode(color));
        }
    }

    /// Applies a text attribute.
    pub fn attr(*_, a: TermAttr): !void {
        if (_.attr_enabled) {
            try _.buf.appendSlice(_.allocator, ansiAttrCode(a));
        }
    }

    /// Appends a UTF-8 byte slice to the terminal output.
    pub fn writeStr(*_, text: []const u8): !void {
        try _.buf.appendSlice(_.allocator, text);
    }

    /// Appends a Unicode scalar codepoint encoded as UTF-8.
    pub fn writeCodepoint(*_, cp: u21): !void {
        let tmp: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &tmp) catch 0;
        if (n > 0) {
            try _.buf.appendSlice(_.allocator, tmp[0..n]);
        }
    }

    /// Appends a newline (`'\n'`).
    pub fn writeln(*_): !void {
        try _.buf.append(_.allocator, '\n');
    }

    /// Returns the accumulated output bytes.
    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }
}

/// Bitflag representation of terminal styles (foreground colors, background colors,
/// and text attributes), mirroring `ascii_canvas::style::Style`.
pub struct Style {
    pub bits: u64,

    /// Creates a default (empty) `Style`.
    pub static fn new(): Style {
        return Style { bits: 0 };
    }

    /// Creates a default (empty) `Style` (`Style::default()`).
    pub static fn default(): Style {
        return Style { bits: 0 };
    }

    /// Combines this style with `other_style` using bitwise OR.
    pub fn with(other_style: Style): Style {
        return Style { bits: _.bits | other_style.bits };
    }

    /// Returns `true` if all bits of `other_style` are set in this style.
    pub fn contains(other_style: Style): bool {
        return _.with(other_style).bits == _.bits;
    }

    /// Checks whether two styles have identical bitmasks.
    pub fn eq(other_style: Style): bool {
        return _.bits == other_style.bits;
    }

    /// Attempts to apply this style to `out_term`.
    pub fn apply(out_term: *AnsiTerminal): !void {
        try out_term.reset();

        if (out_term.supportsColor()) {
            if (_.contains(FG_BLACK)) { try out_term.fg(.Black); }
            if (_.contains(FG_BLUE)) { try out_term.fg(.Blue); }
            if (_.contains(FG_BRIGHT_BLACK)) { try out_term.fg(.BrightBlack); }
            if (_.contains(FG_BRIGHT_BLUE)) { try out_term.fg(.BrightBlue); }
            if (_.contains(FG_BRIGHT_CYAN)) { try out_term.fg(.BrightCyan); }
            if (_.contains(FG_BRIGHT_GREEN)) { try out_term.fg(.BrightGreen); }
            if (_.contains(FG_BRIGHT_MAGENTA)) { try out_term.fg(.BrightMagenta); }
            if (_.contains(FG_BRIGHT_RED)) { try out_term.fg(.BrightRed); }
            if (_.contains(FG_BRIGHT_WHITE)) { try out_term.fg(.BrightWhite); }
            if (_.contains(FG_BRIGHT_YELLOW)) { try out_term.fg(.BrightYellow); }
            if (_.contains(FG_CYAN)) { try out_term.fg(.Cyan); }
            if (_.contains(FG_GREEN)) { try out_term.fg(.Green); }
            if (_.contains(FG_MAGENTA)) { try out_term.fg(.Magenta); }
            if (_.contains(FG_RED)) { try out_term.fg(.Red); }
            if (_.contains(FG_WHITE)) { try out_term.fg(.White); }
            if (_.contains(FG_YELLOW)) { try out_term.fg(.Yellow); }

            if (_.contains(BG_BLACK)) { try out_term.bg(.Black); }
            if (_.contains(BG_BLUE)) { try out_term.bg(.Blue); }
            if (_.contains(BG_BRIGHT_BLACK)) { try out_term.bg(.BrightBlack); }
            if (_.contains(BG_BRIGHT_BLUE)) { try out_term.bg(.BrightBlue); }
            if (_.contains(BG_BRIGHT_CYAN)) { try out_term.bg(.BrightCyan); }
            if (_.contains(BG_BRIGHT_GREEN)) { try out_term.bg(.BrightGreen); }
            if (_.contains(BG_BRIGHT_MAGENTA)) { try out_term.bg(.BrightMagenta); }
            if (_.contains(BG_BRIGHT_RED)) { try out_term.bg(.BrightRed); }
            if (_.contains(BG_BRIGHT_WHITE)) { try out_term.bg(.BrightWhite); }
            if (_.contains(BG_BRIGHT_YELLOW)) { try out_term.bg(.BrightYellow); }
            if (_.contains(BG_CYAN)) { try out_term.bg(.Cyan); }
            if (_.contains(BG_GREEN)) { try out_term.bg(.Green); }
            if (_.contains(BG_MAGENTA)) { try out_term.bg(.Magenta); }
            if (_.contains(BG_RED)) { try out_term.bg(.Red); }
            if (_.contains(BG_WHITE)) { try out_term.bg(.White); }
            if (_.contains(BG_YELLOW)) { try out_term.bg(.Yellow); }
        }

        if (_.contains(BOLD) && out_term.supportsAttr(.Bold)) { try out_term.attr(.Bold); }
        if (_.contains(DIM) && out_term.supportsAttr(.Dim)) { try out_term.attr(.Dim); }
        if (_.contains(ITALIC) && out_term.supportsAttr(.Italic)) { try out_term.attr(.Italic); }
        if (_.contains(UNDERLINE) && out_term.supportsAttr(.Underline)) { try out_term.attr(.Underline); }
        if (_.contains(BLINK) && out_term.supportsAttr(.Blink)) { try out_term.attr(.Blink); }
        if (_.contains(STANDOUT) && out_term.supportsAttr(.Standout)) { try out_term.attr(.Standout); }
        if (_.contains(REVERSE) && out_term.supportsAttr(.Reverse)) { try out_term.attr(.Reverse); }
        if (_.contains(SECURE) && out_term.supportsAttr(.Secure)) { try out_term.attr(.Secure); }
    }
}

/// Default empty style constant.
pub const DEFAULT: Style = Style { bits: 0 };

// Foreground colors (bits 0..15)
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

// Background colors (bits 16..31)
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

// Text attributes (bits 32..39)
pub const BOLD: Style = Style { bits: 1 << 32 };
pub const DIM: Style = Style { bits: 1 << 33 };
pub const ITALIC: Style = Style { bits: 1 << 34 };
pub const UNDERLINE: Style = Style { bits: 1 << 35 };
pub const BLINK: Style = Style { bits: 1 << 36 };
pub const STANDOUT: Style = Style { bits: 1 << 37 };
pub const REVERSE: Style = Style { bits: 1 << 38 };
pub const SECURE: Style = Style { bits: 1 << 39 };

/// Stateful cursor tracking the active terminal style to avoid redundant SGR resets.
pub struct StyleCursor {
    current_style: Style,
    out_term: *AnsiTerminal,

    /// Initializes a `StyleCursor` and applies `Style.default()` to `out_term`.
    pub static fn new(out_term: *AnsiTerminal): !StyleCursor {
        const cur = Style.default();
        try cur.apply(out_term);
        return StyleCursor {
            current_style: cur,
            out_term: out_term,
        };
    }

    /// Returns the underlying terminal pointer.
    pub fn terminal(): *AnsiTerminal {
        return _.out_term;
    }

    /// Updates the terminal style only if it differs from the current style.
    pub fn setStyle(*_, next_style: Style): !void {
        if (!next_style.eq(_.current_style)) {
            try next_style.apply(_.out_term);
            _.current_style = next_style;
        }
    }
}

// ============================================================================
// Unicode Box-Drawing Characters (`lib.rs`)
// ============================================================================

/// Box-drawing direction bitflags.
pub const UP: u8 = 0b0001;
pub const DOWN: u8 = 0b0010;
pub const LEFT: u8 = 0b0100;
pub const RIGHT: u8 = 0b1000;

/// Maps a 4-bit direction bitmask to its Unicode box-drawing codepoint (`u21`).
pub fn boxCharForDirs(dirs: u8): u21 {
    if (dirs == UP) { return 0x2575; } // '╵'
    if (dirs == (UP | DOWN)) { return 0x2502; } // '│'
    if (dirs == (UP | DOWN | LEFT)) { return 0x2524; } // '┤'
    if (dirs == (UP | DOWN | RIGHT)) { return 0x251C; } // '├'
    if (dirs == (UP | DOWN | LEFT | RIGHT)) { return 0x253C; } // '┼'
    if (dirs == (UP | LEFT)) { return 0x2518; } // '┘'
    if (dirs == (UP | RIGHT)) { return 0x2514; } // '└'
    if (dirs == (UP | LEFT | RIGHT)) { return 0x2534; } // '┴'
    if (dirs == DOWN) { return 0x2577; } // '╷'
    if (dirs == (DOWN | LEFT)) { return 0x2510; } // '┐'
    if (dirs == (DOWN | RIGHT)) { return 0x250C; } // '┌'
    if (dirs == (DOWN | LEFT | RIGHT)) { return 0x252C; } // '┬'
    if (dirs == LEFT) { return 0x2576; } // '╶'
    if (dirs == (LEFT | RIGHT)) { return 0x2500; } // '─'
    if (dirs == RIGHT) { return 0x2574; } // '╴'
    return ' ';
}

/// Maps a Unicode box-drawing codepoint back to its 4-bit direction bitmask, or `null`.
pub fn dirsForBoxChar(ch: u21): u8? {
    if (ch == 0x2575) { return UP; }
    if (ch == 0x2502) { return UP | DOWN; }
    if (ch == 0x2524) { return UP | DOWN | LEFT; }
    if (ch == 0x251C) { return UP | DOWN | RIGHT; }
    if (ch == 0x253C) { return UP | DOWN | LEFT | RIGHT; }
    if (ch == 0x2518) { return UP | LEFT; }
    if (ch == 0x2514) { return UP | RIGHT; }
    if (ch == 0x2534) { return UP | LEFT | RIGHT; }
    if (ch == 0x2577) { return DOWN; }
    if (ch == 0x2510) { return DOWN | LEFT; }
    if (ch == 0x250C) { return DOWN | RIGHT; }
    if (ch == 0x252C) { return DOWN | LEFT | RIGHT; }
    if (ch == 0x2576) { return LEFT; }
    if (ch == 0x2500) { return LEFT | RIGHT; }
    if (ch == 0x2574) { return RIGHT; }
    if (ch == ' ') { return 0; }
    return null;
}

/// Combines existing box-drawing directions on `old_ch` with `new_dirs`.
pub fn addDirs(old_ch: u21, new_dirs: u8): u21 {
    let old_dirs: u8 = 0;
    if (d := dirsForBoxChar(old_ch)) {
        old_dirs = d;
    }
    return boxCharForDirs(old_dirs | new_dirs);
}

// ============================================================================
// Geometry Helpers (`Range`, `Point`, `Row`)
// ============================================================================

/// Half-open index range `[start, end)` mirroring `std::ops::Range<usize>`.
pub struct Range {
    pub start: usize,
    pub end: usize,

    /// Constructs a new `Range`.
    pub static fn new(start: usize, end: usize): Range {
        return Range { start: start, end: end };
    }

    /// Returns the number of elements in the range.
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// 2D grid coordinate `(row, column)`.
pub struct Point {
    pub row: usize,
    pub column: usize,

    /// Constructs a new `Point`.
    pub static fn new(row: usize, column: usize): Point {
        return Point { row: row, column: column };
    }
}

/// A rendered row of characters and per-character styles (`row.rs`).
pub struct Row {
    allocator: std.mem.Allocator,
    chars: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),

    /// Constructs a `Row` from slices of codepoints and matching styles.
    pub static fn new(allocator: std.mem.Allocator, chars: []const u21, styles: []const Style): !Row {
        let ch_list = std.ArrayListUnmanaged(u21).empty;
        let st_list = std.ArrayListUnmanaged(Style).empty;
        let count = chars.len;
        if (styles.len < count) {
            count = styles.len;
        }
        try ch_list.appendSlice(allocator, chars[0..count]);
        try st_list.appendSlice(allocator, styles[0..count]);
        return Row {
            allocator: allocator,
            chars: ch_list,
            styles: st_list,
        };
    }

    /// Releases the row's buffers.
    pub fn deinit(*_) {
        _.chars.deinit(_.allocator);
        _.styles.deinit(_.allocator);
    }

    /// Returns the length of the row after trimming trailing ASCII whitespace.
    pub fn trimmedLen(): usize {
        let n = _.chars.items.len;
        while (n > 0 && (_.chars.items[n - 1] == ' ' || _.chars.items[n - 1] == '\t')) {
            n -= 1;
        }
        return n;
    }

    /// Writes this row (with trailing spaces trimmed) to `out_term` using `StyleCursor`.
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

    /// Formats the row as a plain UTF-8 string with trailing spaces trimmed (`Display`).
    pub fn toDisplayString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        const n = _.trimmedLen();
        let i: usize = 0;
        while (i < n) {
            let tmp: [4]u8 = undefined;
            const len = std.unicode.utf8Encode(_.chars.items[i], &tmp) catch 0;
            if (len > 0) {
                try out.appendSlice(allocator, tmp[0..len]);
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Formats the row wrapped in double quotes (`Debug`).
    pub fn toDebugString(allocator: std.mem.Allocator): ![]u8 {
        const inner = try _.toDisplayString(allocator);
        defer allocator.free(inner);
        return try std.fmt.allocPrint(allocator, "\"{s}\"", .{inner});
    }
}

// ============================================================================
// AsciiCanvas (`lib.rs`)
// ============================================================================

/// Fixed-width, auto-growing 2D canvas of Unicode characters and ANSI `Style`s.
pub struct AsciiCanvas {
    allocator: std.mem.Allocator,
    num_columns: usize,
    num_rows: usize,
    characters: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),

    /// Creates a canvas of the given `(initial_rows, initial_columns)` size.
    /// Rows grow automatically as needed, while columns are fixed at creation.
    pub static fn new(allocator: std.mem.Allocator, initial_rows: usize, initial_columns: usize): !AsciiCanvas {
        let chars = std.ArrayListUnmanaged(u21).empty;
        let styles = std.ArrayListUnmanaged(Style).empty;
        const total = initial_rows * initial_columns;
        try chars.ensureTotalCapacity(allocator, total);
        try styles.ensureTotalCapacity(allocator, total);
        let i: usize = 0;
        while (i < total) {
            chars.appendAssumeCapacity(' ');
            styles.appendAssumeCapacity(Style.new());
            i += 1;
        }
        return AsciiCanvas {
            allocator: allocator,
            num_columns: initial_columns,
            num_rows: initial_rows,
            characters: chars,
            styles: styles,
        };
    }

    /// Frees the canvas storage.
    pub fn deinit(*_) {
        _.characters.deinit(_.allocator);
        _.styles.deinit(_.allocator);
    }

    /// Returns the fixed column count of this canvas.
    pub fn columns(): usize {
        return _.num_columns;
    }

    /// Returns the current row count of this canvas.
    pub fn rows(): usize {
        return _.num_rows;
    }

    fn growRowsIfNeeded(*_, target_rows: usize): !void {
        if (target_rows > _.num_rows) {
            const new_cells = (target_rows - _.num_rows) * _.num_columns;
            try _.characters.ensureUnusedCapacity(_.allocator, new_cells);
            try _.styles.ensureUnusedCapacity(_.allocator, new_cells);
            let i: usize = 0;
            while (i < new_cells) {
                _.characters.appendAssumeCapacity(' ');
                _.styles.appendAssumeCapacity(Style.new());
                i += 1;
            }
            _.num_rows = target_rows;
        }
    }

    fn cellIndex(*_, r: usize, c: usize): !usize {
        try _.growRowsIfNeeded(r + 1);
        return r * _.num_columns + c;
    }

    /// Reads the character at `(row, column)`, growing rows if needed.
    pub fn readChar(*_, row: usize, column: usize): !u21 {
        if (column >= _.num_columns) {
            return ' ';
        }
        const idx = try _.cellIndex(row, column);
        return _.characters.items[idx];
    }

    /// Writes `ch` with `cell_style` at `(row, column)`, growing rows if needed.
    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        if (column >= _.num_columns) {
            return;
        }
        const idx = try _.cellIndex(row, column);
        _.characters.items[idx] = ch;
        _.styles.items[idx] = cell_style;
    }

    /// Adds box-drawing directions at `(row, column)` with default style.
    pub fn addBoxDirs(*_, row: usize, column: usize, dirs: u8): !void {
        const old_ch = try _.readChar(row, column);
        const new_ch = addDirs(old_ch, dirs);
        try _.writeChar(row, column, new_ch, Style.new());
    }

    /// Draws a vertical box-drawing line over `row_range` at `column`.
    pub fn drawVerticalLine(*_, row_range: Range, column: usize): !void {
        const count = row_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const r = row_range.start + idx;
            let new_dirs: u8 = UP | DOWN;
            if (idx == 0) {
                new_dirs = DOWN;
            } else if (idx == count - 1) {
                new_dirs = UP;
            }
            try _.addBoxDirs(r, column, new_dirs);
            idx += 1;
        }
    }

    /// Draws a horizontal box-drawing line at `row` over `col_range`.
    pub fn drawHorizontalLine(*_, row: usize, col_range: Range): !void {
        const count = col_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const c = col_range.start + idx;
            let new_dirs: u8 = LEFT | RIGHT;
            if (idx == 0) {
                new_dirs = RIGHT;
            } else if (idx == count - 1) {
                new_dirs = LEFT;
            }
            try _.addBoxDirs(row, c, new_dirs);
            idx += 1;
        }
    }

    /// Writes a slice of Unicode codepoints at `(row, column)` with `cell_style`.
    pub fn writeChars(*_, row: usize, column: usize, chars: []const u21, cell_style: Style): !void {
        let i: usize = 0;
        while (i < chars.len) {
            try _.writeChar(row, column + i, chars[i], cell_style);
            i += 1;
        }
    }

    /// Writes a UTF-8 string at `(row, column)` with `cell_style`.
    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        let i: usize = 0;
        let col = column;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = if (i + seq_len <= text.len) i + seq_len else text.len;
            const cp = std.unicode.utf8Decode(text[i..end]) catch @as(u21, text[i]);
            try _.writeChar(row, col, cp, cell_style);
            col += 1;
            i = end;
        }
    }

    /// Creates a `ShiftedView` anchored at `(row, column)`.
    pub fn shift(*_, row: usize, column: usize): ShiftedView {
        return ShiftedView.new(_, row, column);
    }

    /// Creates a `StyleView` that composes `extra_style` onto all writes.
    pub fn styled(*_, extra_style: Style): StyleView {
        return StyleView.new(_, extra_style);
    }

    /// Converts all rows of this canvas into an owned slice of `Row`s.
    pub fn toStrings(allocator: std.mem.Allocator): ![]Row {
        let out = std.ArrayListUnmanaged(Row).empty;
        let r: usize = 0;
        while (r < _.num_rows) {
            const start = r * _.num_columns;
            const end = start + _.num_columns;
            const row = try Row.new(allocator, _.characters.items[start..end], _.styles.items[start..end]);
            try out.append(allocator, row);
            r += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Writes the entire canvas to `out_term`, followed by a newline per row.
    pub fn writeTo(out_term: *AnsiTerminal): !void {
        const rendered_rows = try _.toStrings(_.allocator);
        defer {
            let k: usize = 0;
            while (k < rendered_rows.len) {
                rendered_rows[k].deinit();
                k += 1;
            }
            _.allocator.free(rendered_rows);
        }
        let i: usize = 0;
        while (i < rendered_rows.len) {
            try rendered_rows[i].writeTo(out_term);
            try out_term.writeln();
            i += 1;
        }
    }
}

// ============================================================================
// Views (`ShiftedView`, `StyleView`)
// ============================================================================

/// A view onto an `AsciiCanvas` offset by a fixed upper-left `Point`.
/// Tracks the maximal `(row, column)` written through it; call `close()` to read it.
pub struct ShiftedView {
    base: *AsciiCanvas,
    upper_left: Point,
    lower_right: Point,
    extra_style: Style,

    /// Creates a new `ShiftedView` anchored at `(row, column)`.
    pub static fn new(base: *AsciiCanvas, row: usize, column: usize): ShiftedView {
        const ul = Point { row: row, column: column };
        return ShiftedView {
            base: base,
            upper_left: ul,
            lower_right: ul,
            extra_style: Style.new(),
        };
    }

    /// Finalizes the view and returns the maximal `(row, column)` written in parent coordinates.
    pub fn close(): Point {
        return _.lower_right;
    }

    fn trackMax(*_, r: usize, c: usize) {
        if (r > _.lower_right.row) {
            _.lower_right.row = r;
        }
        if (c > _.lower_right.column) {
            _.lower_right.column = c;
        }
    }

    /// Returns the available column count in this shifted view.
    pub fn columns(): usize {
        if (_.upper_left.column >= _.base.columns()) {
            return 0;
        }
        return _.base.columns() - _.upper_left.column;
    }

    /// Reads the character at `(row, column)` relative to `upper_left`.
    pub fn readChar(*_, row: usize, column: usize): !u21 {
        return try _.base.readChar(_.upper_left.row + row, _.upper_left.column + column);
    }

    /// Writes `ch` with `cell_style` at `(row, column)` relative to `upper_left`.
    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        const abs_row = _.upper_left.row + row;
        const abs_col = _.upper_left.column + column;
        _.trackMax(abs_row, abs_col);
        try _.base.writeChar(abs_row, abs_col, ch, cell_style.with(_.extra_style));
    }

    /// Adds box-drawing directions at `(row, column)` relative to `upper_left`.
    pub fn addBoxDirs(*_, row: usize, column: usize, dirs: u8): !void {
        const old_ch = try _.readChar(row, column);
        const new_ch = addDirs(old_ch, dirs);
        try _.writeChar(row, column, new_ch, Style.new());
    }

    /// Draws a vertical line relative to `upper_left`.
    pub fn drawVerticalLine(*_, row_range: Range, column: usize): !void {
        const count = row_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const r = row_range.start + idx;
            let new_dirs: u8 = UP | DOWN;
            if (idx == 0) {
                new_dirs = DOWN;
            } else if (idx == count - 1) {
                new_dirs = UP;
            }
            try _.addBoxDirs(r, column, new_dirs);
            idx += 1;
        }
    }

    /// Draws a horizontal line relative to `upper_left`.
    pub fn drawHorizontalLine(*_, row: usize, col_range: Range): !void {
        const count = col_range.len();
        let idx: usize = 0;
        while (idx < count) {
            const c = col_range.start + idx;
            let new_dirs: u8 = LEFT | RIGHT;
            if (idx == 0) {
                new_dirs = RIGHT;
            } else if (idx == count - 1) {
                new_dirs = LEFT;
            }
            try _.addBoxDirs(row, c, new_dirs);
            idx += 1;
        }
    }

    /// Writes a UTF-8 string relative to `upper_left`.
    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        let i: usize = 0;
        let col = column;
        while (i < text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
            const end = if (i + seq_len <= text.len) i + seq_len else text.len;
            const cp = std.unicode.utf8Decode(text[i..end]) catch @as(u21, text[i]);
            try _.writeChar(row, col, cp, cell_style);
            col += 1;
            i = end;
        }
    }

    /// Returns a nested `ShiftedView` with an additional offset.
    pub fn shift(*_, row: usize, column: usize): ShiftedView {
        return ShiftedView.new(_.base, _.upper_left.row + row, _.upper_left.column + column);
    }
}

/// A view onto an `AsciiCanvas` that applies an additional `Style` to all writes.
pub struct StyleView {
    base: *AsciiCanvas,
    extra_style: Style,

    /// Creates a new `StyleView` wrapping `base` with `extra_style`.
    pub static fn new(base: *AsciiCanvas, extra_style: Style): StyleView {
        return StyleView {
            base: base,
            extra_style: extra_style,
        };
    }

    /// Returns the column count of the underlying canvas.
    pub fn columns(): usize {
        return _.base.columns();
    }

    /// Reads the character at `(row, column)`.
    pub fn readChar(*_, row: usize, column: usize): !u21 {
        return try _.base.readChar(row, column);
    }

    /// Writes `ch` with `cell_style.with(extra_style)`.
    pub fn writeChar(*_, row: usize, column: usize, ch: u21, cell_style: Style): !void {
        try _.base.writeChar(row, column, ch, cell_style.with(_.extra_style));
    }

    /// Writes a UTF-8 string with `cell_style.with(extra_style)`.
    pub fn writeStr(*_, row: usize, column: usize, text: []const u8, cell_style: Style): !void {
        try _.base.writeStr(row, column, text, cell_style.with(_.extra_style));
    }

    /// Returns a nested `StyleView` composing an additional style.
    pub fn styled(*_, more_style: Style): StyleView {
        return StyleView.new(_.base, _.extra_style.with(more_style));
    }
}
