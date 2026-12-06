// Type definitions for CP

export enum TermColor {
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
    Yellow
}

export enum TermAttr {
    Bold,
    Dim,
    Italic,
    Underline,
    Blink,
    Standout,
    Reverse,
    Secure
}

export fn ansiFgCode(color: TermColor): &[]u8;
export fn ansiBgCode(color: TermColor): &[]u8;
export fn ansiAttrCode(a: TermAttr): &[]u8;
export class AnsiTerminal {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    color_enabled: bool,
    attr_enabled: bool,
    fn new(allocator: std.mem.Allocator): AnsiTerminal;
    fn plain(allocator: std.mem.Allocator): AnsiTerminal;
    fn deinit(_: auto);
    fn supportsColor(): bool;
    fn supportsAttr(a: TermAttr): bool;
    fn reset(_: auto): !void;
    fn fg(_: auto, color: TermColor): !void;
    fn bg(_: auto, color: TermColor): !void;
    fn attr(_: auto, a: TermAttr): !void;
    fn writeStr(_: auto, text: &[]u8): !void;
    fn writeCodepoint(_: auto, cp: u21): !void;
    fn writeln(_: auto): !void;
    fn asSlice(): &[]u8;
}

export class Style {
    bits: u64,
    fn new(): Style;
    fn default(): Style;
    fn with(other_style: Style): Style;
    fn contains(other_style: Style): bool;
    fn eq(other_style: Style): bool;
    fn apply(out_term: &mut AnsiTerminal): !void;
}

export class StyleCursor {
    current_style: Style,
    out_term: &mut AnsiTerminal,
    fn new(out_term: &mut AnsiTerminal): !StyleCursor;
    fn terminal(): &mut AnsiTerminal;
    fn setStyle(_: auto, next_style: Style): !void;
}

export fn boxCharForDirs(dirs: u8): u21;
export fn dirsForBoxChar(ch: u21): u8?;
export fn addDirs(old_ch: u21, new_dirs: u8): u21;
export class Range {
    start: usize,
    end: usize,
    fn new(start: usize, end: usize): Range;
    fn len(): usize;
}

export class Point {
    row: usize,
    column: usize,
    fn new(row: usize, column: usize): Point;
}

export class Row {
    allocator: std.mem.Allocator,
    chars: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),
    fn new(allocator: std.mem.Allocator, chars: &[]u21, styles: &[]Style): !Row;
    fn deinit(_: auto);
    fn trimmedLen(): usize;
    fn writeTo(out_term: &mut AnsiTerminal): !void;
    fn toDisplayString(allocator: std.mem.Allocator): ![]u8;
    fn toDebugString(allocator: std.mem.Allocator): ![]u8;
}

export class AsciiCanvas {
    allocator: std.mem.Allocator,
    num_columns: usize,
    num_rows: usize,
    characters: std.ArrayListUnmanaged(u21),
    styles: std.ArrayListUnmanaged(Style),
    fn new(allocator: std.mem.Allocator, initial_rows: usize, initial_columns: usize): !AsciiCanvas;
    fn deinit(_: auto);
    fn columns(): usize;
    fn rows(): usize;
    fn growRowsIfNeeded(_: auto, target_rows: usize): !void;
    fn cellIndex(_: auto, r: usize, c: usize): !usize;
    fn readChar(_: auto, row: usize, column: usize): !u21;
    fn writeChar(_: auto, row: usize, column: usize, ch: u21, cell_style: Style): !void;
    fn addBoxDirs(_: auto, row: usize, column: usize, dirs: u8): !void;
    fn drawVerticalLine(_: auto, row_range: Range, column: usize): !void;
    fn drawHorizontalLine(_: auto, row: usize, col_range: Range): !void;
    fn writeChars(_: auto, row: usize, column: usize, chars: &[]u21, cell_style: Style): !void;
    fn writeStr(_: auto, row: usize, column: usize, text: &[]u8, cell_style: Style): !void;
    fn shift(_: auto, row: usize, column: usize): ShiftedView;
    fn styled(_: auto, extra_style: Style): StyleView;
    fn toStrings(allocator: std.mem.Allocator): ![]Row;
    fn writeTo(out_term: &mut AnsiTerminal): !void;
}

export class ShiftedView {
    base: &mut AsciiCanvas,
    upper_left: Point,
    lower_right: Point,
    extra_style: Style,
    fn new(base: &mut AsciiCanvas, row: usize, column: usize): ShiftedView;
    fn close(): Point;
    fn trackMax(_: auto, r: usize, c: usize);
    fn columns(): usize;
    fn readChar(_: auto, row: usize, column: usize): !u21;
    fn writeChar(_: auto, row: usize, column: usize, ch: u21, cell_style: Style): !void;
    fn addBoxDirs(_: auto, row: usize, column: usize, dirs: u8): !void;
    fn drawVerticalLine(_: auto, row_range: Range, column: usize): !void;
    fn drawHorizontalLine(_: auto, row: usize, col_range: Range): !void;
    fn writeStr(_: auto, row: usize, column: usize, text: &[]u8, cell_style: Style): !void;
    fn shift(_: auto, row: usize, column: usize): ShiftedView;
}

export class StyleView {
    base: &mut AsciiCanvas,
    extra_style: Style,
    fn new(base: &mut AsciiCanvas, extra_style: Style): StyleView;
    fn columns(): usize;
    fn readChar(_: auto, row: usize, column: usize): !u21;
    fn writeChar(_: auto, row: usize, column: usize, ch: u21, cell_style: Style): !void;
    fn writeStr(_: auto, row: usize, column: usize, text: &[]u8, cell_style: Style): !void;
    fn styled(_: auto, more_style: Style): StyleView;
}

