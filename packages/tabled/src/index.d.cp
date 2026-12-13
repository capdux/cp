// Type definitions for CP

export class ANSIStr {
    prefix: &[]u8,
    suffix: &[]u8,
    fn init(prefix: &[]u8, suffix: &[]u8): ANSIStr;
    fn empty(): ANSIStr;
    fn default(): ANSIStr;
    fn withReset(prefix: &[]u8): ANSIStr;
    fn isEmpty(): bool;
    fn getPrefix(): &[]u8;
    fn getSuffix(): &[]u8;
    fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn fmtWrapped(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8): !void;
    fn eql(other: ANSIStr): bool;
    fn order(other: ANSIStr): std.math.Order;
    fn toOwned(alloc: std.mem.Allocator): !ANSIBuf;
    fn toBufView(): ANSIBuf;
}

export class ANSIBuf {
    prefix: &[]u8,
    suffix: &[]u8,
    owned_prefix: ([]u8)?,
    owned_suffix: ([]u8)?,
    fn empty(): ANSIBuf;
    fn default(): ANSIBuf;
    fn init(alloc: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): !ANSIBuf;
    fn borrowed(prefix: &[]u8, suffix: &[]u8): ANSIBuf;
    fn fromAnsiStr(alloc: std.mem.Allocator, s: ANSIStr): !ANSIBuf;
    fn withReset(alloc: std.mem.Allocator, prefix: &[]u8): !ANSIBuf;
    fn parseFromStr(alloc: std.mem.Allocator, value: &[]u8): !ANSIBuf?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ANSIBuf;
    fn isEmpty(): bool;
    fn getPrefix(): &[]u8;
    fn getSuffix(): &[]u8;
    fn asRef(): ANSIStr;
    fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn fmtWrapped(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), text: &[]u8): !void;
    fn eql(other: ANSIBuf): bool;
    fn eqlStr(other: ANSIStr): bool;
    fn order(other: ANSIBuf): std.math.Order;
}

export fn stripAnsiAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn getLineWidth(text: &[]u8): usize;
export fn getTextWidth(text: &[]u8): usize;
export fn getTextDimension(text: &[]u8): TextDimension;
export fn countLines(s: &[]u8): usize;
export enum AlignmentHorizontal {
    Center,
    Left,
    Right
}

export enum AlignmentVertical {
    Center,
    Top,
    Bottom
}

export class Position {
    row: usize,
    col: usize,
    fn init(row: usize, col: usize): Position;
    fn default(): Position;
    fn hasIntersection(point: Position): bool;
    fn hasCoverage(point: Position): bool;
    fn add(d_row: usize, d_col: usize): Position;
    fn addPos(other: Position): Position;
    fn sub(d_row: usize, d_col: usize): Position;
    fn subPos(other: Position): Position;
    fn addAssign(_: auto, d_row: usize, d_col: usize);
    fn subAssign(_: auto, d_row: usize, d_col: usize);
    fn eql(other: Position): bool;
    fn order(other: Position): std.math.Order;
    fn toEntity(): Entity;
}

export class Indent {
    fill: u21,
    size: usize,
    fn init(size: usize, fill: u21): Indent;
    fn spaced(size: usize): Indent;
    fn zero(): Indent;
    fn default(): Indent;
    fn isEmpty(): bool;
    fn eql(other: Indent): bool;
}

export class Formatting {
    horizontal_trim: bool,
    vertical_trim: bool,
    allow_lines_alignment: bool,
    fn init(horizontal_trim: bool, vertical_trim: bool, lines_alignment: bool): Formatting;
    fn default(): Formatting;
    fn eql(other: Formatting): bool;
}

export class SidesIndent {
    top: Indent,
    bottom: Indent,
    left: Indent,
    right: Indent,
    fn init(left: Indent, right: Indent, top: Indent, bottom: Indent): SidesIndent;
    fn filled(value: Indent): SidesIndent;
    fn zero(): SidesIndent;
    fn default(): SidesIndent;
    fn isEmpty(): bool;
    fn eql(other: SidesIndent): bool;
}

export class SidesOffset {
    top: Offset,
    bottom: Offset,
    left: Offset,
    right: Offset,
    fn init(left: Offset, right: Offset, top: Offset, bottom: Offset): SidesOffset;
    fn filled(value: Offset): SidesOffset;
    fn default(): SidesOffset;
    fn eql(other: SidesOffset): bool;
}

export class SidesAnsiStr {
    top: ANSIStr,
    bottom: ANSIStr,
    left: ANSIStr,
    right: ANSIStr,
    fn init(left: ANSIStr, right: ANSIStr, top: ANSIStr, bottom: ANSIStr): SidesAnsiStr;
    fn filled(value: ANSIStr): SidesAnsiStr;
    fn empty(): SidesAnsiStr;
    fn isEmpty(): bool;
    fn eql(other: SidesAnsiStr): bool;
}

export class SidesOptAnsiBuf {
    top: ANSIBuf?,
    bottom: ANSIBuf?,
    left: ANSIBuf?,
    right: ANSIBuf?,
    fn init(left: ANSIBuf?, right: ANSIBuf?, top: ANSIBuf?, bottom: ANSIBuf?): SidesOptAnsiBuf;
    fn empty(): SidesOptAnsiBuf;
    fn default(): SidesOptAnsiBuf;
    fn isEmpty(): bool;
    fn clone(alloc: std.mem.Allocator): !SidesOptAnsiBuf;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompactConfig {
    borders: BordersChar,
    border_colors: BordersAnsiStr,
    margin: SidesIndent,
    margin_color: SidesAnsiStr,
    padding: SidesIndent,
    padding_color: SidesAnsiStr,
    halignment: AlignmentHorizontal,
    fn init(): CompactConfig;
    fn default(): CompactConfig;
    fn setMargin(margin: SidesIndent): CompactConfig;
    fn setMarginMut(_: auto, margin: SidesIndent);
    fn getMargin(): SidesIndent;
    fn setBorders(borders: BordersChar): CompactConfig;
    fn setBordersMut(_: auto, borders: BordersChar);
    fn getBorders(): BordersChar;
    fn setBordersColor(borders: BordersAnsiStr): CompactConfig;
    fn setBordersColorMut(_: auto, borders: BordersAnsiStr);
    fn getBordersColor(): BordersAnsiStr;
    fn setPadding(padding: SidesIndent): CompactConfig;
    fn setPaddingMut(_: auto, padding: SidesIndent);
    fn getPadding(): SidesIndent;
    fn setAlignmentHorizontal(alignment: AlignmentHorizontal): CompactConfig;
    fn setAlignmentHorizontalMut(_: auto, alignment: AlignmentHorizontal);
    fn getAlignmentHorizontal(): AlignmentHorizontal;
    fn setMarginColor(color: SidesAnsiStr): CompactConfig;
    fn setMarginColorMut(_: auto, color: SidesAnsiStr);
    fn getMarginColor(): SidesAnsiStr;
    fn setPaddingColor(color: SidesAnsiStr): CompactConfig;
    fn setPaddingColorMut(_: auto, color: SidesAnsiStr);
    fn getPaddingColor(): SidesAnsiStr;
    fn eql(other: CompactConfig): bool;
}

export class GridShape {
    count_rows: usize,
    count_cols: usize,
    fn init(count_rows: usize, count_cols: usize): GridShape;
}

export class SpannedConfig {
    margin: MarginSides,
    padding: EntityMap(SidesIndent),
    padding_color: EntityMap(SidesOptAnsiBuf),
    alignment_h: EntityMap(AlignmentHorizontal),
    alignment_v: EntityMap(AlignmentVertical),
    formatting_trim_h: EntityMap(bool),
    formatting_trim_v: EntityMap(bool),
    formatting_line_alignment: EntityMap(bool),
    span_columns: std.AutoHashMapUnmanaged(Position, usize),
    span_rows: std.AutoHashMapUnmanaged(Position, usize),
    borders: BordersConfig(u21),
    borders_colors: BordersConfig(ANSIBuf),
    borders_missing_char: u21,
    horizontal_chars: std.AutoHashMapUnmanaged(PosOffsetKey, u21),
    horizontal_chars_pos: std.AutoHashMapUnmanaged(Position, void),
    horizontal_colors: std.AutoHashMapUnmanaged(PosOffsetKey, ANSIBuf),
    vertical_chars: std.AutoHashMapUnmanaged(PosOffsetKey, u21),
    vertical_chars_pos: std.AutoHashMapUnmanaged(Position, void),
    vertical_colors: std.AutoHashMapUnmanaged(PosOffsetKey, ANSIBuf),
    justification: EntityMap(u21),
    justification_color: EntityMap(ANSIBuf?),
    fn init(): SpannedConfig;
    fn default(): SpannedConfig;
    fn fromCompactConfig(alloc: std.mem.Allocator, compact: CompactConfig): !SpannedConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setMargin(_: auto, margin: SidesIndent);
    fn setMarginColor(_: auto, margin: SidesOptAnsiBuf);
    fn setMarginOffset(_: auto, margin: SidesOffset);
    fn getMargin(): SidesIndent;
    fn getMarginColor(): SidesOptAnsiBuf;
    fn getMarginOffset(): SidesOffset;
    fn hasMargin(): bool;
    fn removeBorders(_: auto);
    fn removeBordersColors(_: auto);
    fn removeColorLineHorizontal(_: auto);
    fn removeColorLineVertical(_: auto);
    fn removeHorizontalChars(_: auto);
    fn removeVerticalChars(_: auto);
    fn setBorders(_: auto, borders: BordersChar);
    fn getBorderDefault(): u21?;
    fn setBorderDefault(_: auto, c: u21);
    fn getBorders(): BordersChar;
    fn insertHorizontalLine(_: auto, alloc: std.mem.Allocator, line: usize, val: HorizontalLineChar): !void;
    fn removeHorizontalLine(_: auto, alloc: std.mem.Allocator, line: usize, count_rows: usize);
    fn getHorizontalLine(line: usize): HorizontalLineChar?;
    fn insertVerticalLine(_: auto, alloc: std.mem.Allocator, line: usize, val: VerticalLineChar): !void;
    fn removeVerticalLine(_: auto, alloc: std.mem.Allocator, line: usize, count_columns: usize);
    fn getVerticalLine(line: usize): VerticalLineChar?;
    fn setHorizontalChar(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void;
    fn lookupHorizontalChar(pos: Position, offset: usize, end: usize): u21?;
    fn isOverriddenHorizontal(pos: Position): bool;
    fn removeOverriddenHorizontal(_: auto, alloc: std.mem.Allocator, pos: Position);
    fn setVerticalChar(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void;
    fn lookupVerticalChar(pos: Position, offset: usize, end: usize): u21?;
    fn isOverriddenVertical(pos: Position): bool;
    fn removeOverriddenVertical(_: auto, alloc: std.mem.Allocator, pos: Position);
    fn setHorizontalCharColor(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void;
    fn lookupHorizontalColor(pos: Position, offset: usize, end: usize): ANSIBuf?;
    fn setVerticalCharColor(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void;
    fn lookupVerticalColor(pos: Position, offset: usize, end: usize): ANSIBuf?;
    fn setPadding(_: auto, alloc: std.mem.Allocator, entity: Entity, padding: SidesIndent): !void;
    fn setPaddingColor(_: auto, alloc: std.mem.Allocator, entity: Entity, padding: SidesOptAnsiBuf): !void;
    fn getPadding(pos: Position): SidesIndent;
    fn getPaddingColor(pos: Position): SidesOptAnsiBuf;
    fn setTrimHorizontal(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn getTrimHorizontal(pos: Position): bool;
    fn setTrimVertical(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn getTrimVertical(pos: Position): bool;
    fn setLineAlignment(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn getLineAlignment(pos: Position): bool;
    fn getFormatting(pos: Position): Formatting;
    fn setAlignmentVertical(_: auto, alloc: std.mem.Allocator, entity: Entity, alignment: AlignmentVertical): !void;
    fn getAlignmentVertical(pos: Position): AlignmentVertical;
    fn setAlignmentHorizontal(_: auto, alloc: std.mem.Allocator, entity: Entity, alignment: AlignmentHorizontal): !void;
    fn getAlignmentHorizontal(pos: Position): AlignmentHorizontal;
    fn setBorder(_: auto, alloc: std.mem.Allocator, pos: Position, border: BorderChar): !void;
    fn getBorder(pos: Position, shape: GridShape): BorderChar;
    fn getBorderColor(pos: Position, shape: GridShape): BorderAnsiBuf;
    fn setBordersMissing(_: auto, c: u21);
    fn getBordersMissing(): u21;
    fn getBorderColorDefault(): ANSIBuf?;
    fn setBorderColorDefault(_: auto, clr: ANSIBuf);
    fn getColorBorders(): BordersAnsiBuf;
    fn setBordersColor(_: auto, clrs: BordersAnsiBuf);
    fn setBorderColor(_: auto, alloc: std.mem.Allocator, pos: Position, border: BorderAnsiBuf): !void;
    fn removeBorder(_: auto, pos: Position, shape: GridShape);
    fn removeBorderColor(_: auto, pos: Position, shape: GridShape);
    fn getJustification(pos: Position): u21;
    fn getJustificationColor(pos: Position): ANSIBuf?;
    fn setJustification(_: auto, alloc: std.mem.Allocator, entity: Entity, c: u21): !void;
    fn setJustificationColor(_: auto, alloc: std.mem.Allocator, entity: Entity, color: ANSIBuf?): !void;
    fn getColumnSpan(pos: Position): usize?;
    fn getRowSpan(pos: Position): usize?;
    fn removeColumnSpans(_: auto);
    fn removeRowSpans(_: auto);
    fn setColumnSpan(_: auto, alloc: std.mem.Allocator, pos: Position, span: usize): !void;
    fn hasColumnSpans(): bool;
    fn setRowSpan(_: auto, alloc: std.mem.Allocator, pos: Position, span: usize): !void;
    fn hasRowSpans(): bool;
    fn hasBorderColors(): bool;
    fn hasOffsetChars(): bool;
    fn hasJustification(): bool;
    fn hasPadding(): bool;
    fn hasPaddingColor(): bool;
    fn hasFormatting(): bool;
    fn hasAlignmentVertical(): bool;
    fn hasAlignmentHorizontal(): bool;
    fn getIntersection(pos: Position, shape: GridShape): u21?;
    fn getHorizontal(pos: Position, count_rows: usize): u21?;
    fn getVertical(pos: Position, count_columns: usize): u21?;
    fn getHorizontalColor(pos: Position, count_rows: usize): ANSIBuf?;
    fn getVerticalColor(pos: Position, count_columns: usize): ANSIBuf?;
    fn getIntersectionColor(pos: Position, shape: GridShape): ANSIBuf?;
    fn hasHorizontal(row: usize, count_rows: usize): bool;
    fn hasVertical(col: usize, count_columns: usize): bool;
    fn countHorizontal(count_rows: usize): usize;
    fn countVertical(count_columns: usize): usize;
    fn isCellVisible(pos: Position): bool;
    fn isCellCoveredByColumnSpan(pos: Position): bool;
    fn isCellCoveredByRowSpan(pos: Position): bool;
    fn isCellCoveredByBothSpans(pos: Position): bool;
}

export class Text {
    text: &[]u8,
    owned_text: ([]u8)?,
    width: usize,
    lines: std.ArrayList(StrWithWidth),
    fn init(alloc: std.mem.Allocator, text: &[]u8): !Text;
    fn initOwned(alloc: std.mem.Allocator, text: &[]u8): !Text;
    fn empty(): Text;
    fn exact(text: &[]u8, width: usize, lines: std.ArrayList(StrWithWidth)): Text;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Text;
    fn getText(): &[]u8;
    fn asStr(): &[]u8;
    fn line(i: usize): &[]u8;
    fn countLines(): usize;
    fn getWidth(): usize;
    fn lineWidth(i: usize): usize;
    fn setText(_: auto, alloc: std.mem.Allocator, new_text: &[]u8): !void;
    fn eql(other: Text): bool;
}

export class VecRecords {
    data: std.ArrayList(std.ArrayList(Text)),
    count_rows: usize,
    count_cols: usize,
    fn empty(): VecRecords;
    fn fromSlices(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !VecRecords;
    fn fromSlicesOwned(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !VecRecords;
    fn withSize(data: std.ArrayList(std.ArrayList(Text)), count_rows: usize, count_cols: usize): VecRecords;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushRow(_: auto, alloc: std.mem.Allocator, row_cells: &[]&[]u8): !void;
    fn pushRowOwned(_: auto, alloc: std.mem.Allocator, row_cells: &[]&[]u8): !void;
    fn setCell(_: auto, alloc: std.mem.Allocator, pos: Position, new_text: &[]u8): !void;
    fn countColumns(): usize;
    fn countRows(): usize;
    fn hintCountRows(): usize?;
    fn getText(pos: Position): &[]u8;
    fn countLines(pos: Position): usize;
    fn getLine(pos: Position, line_idx: usize): &[]u8;
    fn getLineWidth(pos: Position, line_idx: usize): usize;
    fn getWidth(pos: Position): usize;
    fn getCell(pos: Position): Text?;
    fn rowAt(row: usize): &[]Text;
}

export class IterRecords {
    rows: &[]&[]&[]u8,
    count_columns: usize,
    count_rows: usize?,
    fn init(rows: &[]&[]&[]u8, count_columns: usize, count_rows: usize?): IterRecords;
    fn fromSlices(rows: &[]&[]&[]u8): IterRecords;
    fn countColumns(): usize;
    fn hintCountRows(): usize?;
    fn countRows(): usize;
    fn getText(pos: Position): &[]u8;
    fn countLines(pos: Position): usize;
    fn getLine(pos: Position, line_idx: usize): &[]u8;
    fn getLineWidth(pos: Position, line_idx: usize): usize;
    fn getWidth(pos: Position): usize;
}

export enum EitherStringTag {
    Borrowed,
    Owned
}

export class UTF8Writer {
    buf: std.ArrayList(u8),
    fn init(): UTF8Writer;
    fn initCapacity(alloc: std.mem.Allocator, cap: usize): !UTF8Writer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeStr(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeByte(_: auto, alloc: std.mem.Allocator, b: u8): !void;
    fn writeCodepoint(_: auto, alloc: std.mem.Allocator, cp: u21): !void;
    fn writeRepeat(_: auto, alloc: std.mem.Allocator, cp: u21, count: usize): !void;
    fn writeNewline(_: auto, alloc: std.mem.Allocator): !void;
    fn writeUsize(_: auto, alloc: std.mem.Allocator, value: usize): !void;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn clear(_: auto);
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class SplitWidthResult {
    left: &[]u8,
    right: &[]u8,
    left_width: usize,
}

export class DecodedChar {
    cp: u21,
    len: usize,
}

export fn decodeUtf8At(text: &[]u8, idx: usize): DecodedChar;
export fn countChars(text: &[]u8, ignore_ansi: bool): usize;
export fn splitAtWidth(text: &[]u8, max_width: usize): SplitWidthResult;
export fn cutStr(alloc: std.mem.Allocator, text: &[]u8, max_width: usize): ![]u8;
export fn truncateLine(alloc: std.mem.Allocator, line: &[]u8, max_width: usize, suffix: &[]u8, suffix_color: ANSIStr?): ![]u8;
export fn truncateMultiline(alloc: std.mem.Allocator, text: &[]u8, max_width: usize, suffix: &[]u8, suffix_color: ANSIStr?): ![]u8;
export fn wrapLineHard(alloc: std.mem.Allocator, line: &[]u8, max_width: usize): ![]u8;
export fn wrapLineKeepWords(alloc: std.mem.Allocator, line: &[]u8, max_width: usize): ![]u8;
export fn wrapText(alloc: std.mem.Allocator, text: &[]u8, max_width: usize, keep_words: bool): ![]u8;
export fn escapeDebug(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn cleanCharset(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn limitLines(alloc: std.mem.Allocator, text: &[]u8, max_lines: usize): ![]u8;
export fn increaseLines(alloc: std.mem.Allocator, text: &[]u8, min_lines: usize): ![]u8;
export fn toUpperAscii(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn toLowerAscii(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export fn padRightWidth(alloc: std.mem.Allocator, text: &[]u8, target_width: usize, fill: u21): ![]u8;
export fn padLeftWidth(alloc: std.mem.Allocator, text: &[]u8, target_width: usize, fill: u21): ![]u8;
export fn padCenterWidth(alloc: std.mem.Allocator, text: &[]u8, target_width: usize, fill: u21): ![]u8;
export fn formatUsize(alloc: std.mem.Allocator, val: usize): ![]u8;
export fn formatI64(alloc: std.mem.Allocator, val: i64): ![]u8;
export fn formatF64(alloc: std.mem.Allocator, val: f64): ![]u8;
export class LayoutIterator {
    count_rows: usize,
    count_cols: usize,
    row: usize,
    col: usize,
    fn init(count_rows: usize, count_cols: usize): LayoutIterator;
    fn next(_: auto): struct { row: usize, col: usize }?;
    fn reset(_: auto);
    fn remaining(): usize;
}

export class ColumnMajorIterator {
    count_rows: usize,
    count_cols: usize,
    row: usize,
    col: usize,
    fn init(count_rows: usize, count_cols: usize): ColumnMajorIterator;
    fn next(_: auto): struct { row: usize, col: usize }?;
    fn reset(_: auto);
}

export fn sumUsize(values: &[]usize): usize;
export fn maxUsize(values: &[]usize): usize;
export fn minUsize(values: &[]usize): usize;
export class EmptyRecords {
    rows: usize,
    cols: usize,
    fn init(rows: usize, cols: usize): EmptyRecords;
    fn empty(): EmptyRecords;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn hintCountRows(): usize?;
    fn isEmpty(): bool;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
    fn getLine(pos: Position, line: usize): &[]u8;
    fn getLineWidth(pos: Position, line: usize): usize;
    fn pushRow(_: auto);
    fn pushColumn(_: auto);
    fn removeRow(_: auto, row: usize);
    fn removeColumn(_: auto, col: usize);
}

export class BufRecords {
    inner: IterRecords,
    sniff_limit: usize,
    fn init(inner: IterRecords, sniff_limit: usize): BufRecords;
    fn countColumns(): usize;
    fn countRows(): usize;
    fn hintCountRows(): usize?;
    fn sniffedRowCount(): usize;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
    fn getLine(pos: Position, line: usize): &[]u8;
    fn getLineWidth(pos: Position, line: usize): usize;
    fn materializeSniffed(alloc: std.mem.Allocator): !VecRecords;
}

export class LimitRowRecords {
    inner: IterRecords,
    limit: usize,
    fn init(inner: IterRecords, limit: usize): LimitRowRecords;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn hintCountRows(): usize?;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
}

export class LimitColumnRecords {
    inner: IterRecords,
    limit: usize,
    fn init(inner: IterRecords, limit: usize): LimitColumnRecords;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn hintCountRows(): usize?;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
}

export class SkipRowRecords {
    inner: IterRecords,
    skip: usize,
    fn init(inner: IterRecords, skip: usize): SkipRowRecords;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn hintCountRows(): usize?;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
}

export class TruncateRecords {
    inner: VecRecords,
    max_width: usize,
    fn fromRecords(alloc: std.mem.Allocator, src: &VecRecords, max_width: usize, suffix: &[]u8): !TruncateRecords;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn countRows(): usize;
    fn countColumns(): usize;
    fn getText(pos: Position): &[]u8;
}

export class ResizableRecords {
    inner: VecRecords,
    fn empty(): ResizableRecords;
    fn fromVecRecords(recs: VecRecords): ResizableRecords;
    fn fromSlices(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !ResizableRecords;
    fn filled(alloc: std.mem.Allocator, rows: usize, cols: usize, fill: &[]u8): !ResizableRecords;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ResizableRecords;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn isEmpty(): bool;
    fn hintCountRows(): usize?;
    fn getText(pos: Position): &[]u8;
    fn getWidth(pos: Position): usize;
    fn countLines(pos: Position): usize;
    fn getLine(pos: Position, line: usize): &[]u8;
    fn getLineWidth(pos: Position, line: usize): usize;
    fn asVecRecords(_: auto): &VecRecords;
    fn asVecRecordsMut(_: auto): &mut VecRecords;
    fn setCell(_: auto, alloc: std.mem.Allocator, pos: Position, new_text: &[]u8): !void;
    fn swap(_: auto, lhs: Position, rhs: Position);
    fn pushRow(_: auto, alloc: std.mem.Allocator, cells: &[]&[]u8): !void;
    fn pushEmptyRow(_: auto, alloc: std.mem.Allocator): !void;
    fn insertRow(_: auto, alloc: std.mem.Allocator, index: usize, cells: &[]&[]u8): !void;
    fn insertEmptyRow(_: auto, alloc: std.mem.Allocator, index: usize): !void;
    fn removeRow(_: auto, alloc: std.mem.Allocator, index: usize);
    fn swapRow(_: auto, lhs: usize, rhs: usize);
    fn truncateRows(_: auto, alloc: std.mem.Allocator, len: usize);
    fn pushColumn(_: auto, alloc: std.mem.Allocator, cells: &[]&[]u8): !void;
    fn pushEmptyColumn(_: auto, alloc: std.mem.Allocator): !void;
    fn insertColumn(_: auto, alloc: std.mem.Allocator, index: usize, cells: &[]&[]u8): !void;
    fn insertEmptyColumn(_: auto, alloc: std.mem.Allocator, index: usize): !void;
    fn removeColumn(_: auto, alloc: std.mem.Allocator, index: usize);
    fn swapColumn(_: auto, lhs: usize, rhs: usize);
    fn truncateColumns(_: auto, alloc: std.mem.Allocator, len: usize);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn transpose(_: auto, alloc: std.mem.Allocator): !void;
    fn reverseRows(_: auto);
    fn reverseColumns(_: auto);
    fn rotateLeft(_: auto, alloc: std.mem.Allocator): !void;
    fn rotateRight(_: auto, alloc: std.mem.Allocator): !void;
    fn rotateTop(_: auto);
    fn rotateBottom(_: auto);
    fn extractRange(_: auto, alloc: std.mem.Allocator, row_start: usize, row_end: usize, col_start: usize, col_end: usize): !void;
    fn concatHorizontal(_: auto, alloc: std.mem.Allocator, other: &ResizableRecords, default_cell: &[]u8): !void;
    fn concatVertical(_: auto, alloc: std.mem.Allocator, other: &ResizableRecords, default_cell: &[]u8): !void;
}

export class ColoredConfig {
    spanned: SpannedConfig,
    colors: EntityColorMap,
    fn init(): ColoredConfig;
    fn fromSpanned(spanned: SpannedConfig): ColoredConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asSpanned(_: auto): &SpannedConfig;
    fn asSpannedMut(_: auto): &mut SpannedConfig;
    fn colorsView(_: auto): ColorsView;
    fn setColor(_: auto, alloc: std.mem.Allocator, entity: Entity, color: ANSIBuf): !void;
    fn removeColor(_: auto, alloc: std.mem.Allocator, entity: Entity);
    fn getColor(pos: Position): ANSIStr?;
    fn isColorsEmpty(): bool;
    fn setBorders(_: auto, borders: BordersChar);
    fn getBorders(): BordersChar;
    fn removeBorders(_: auto);
    fn setBordersColor(_: auto, clrs: BordersAnsiBuf);
    fn getBordersColor(): BordersAnsiBuf;
    fn removeBordersColors(_: auto);
    fn setBorder(_: auto, alloc: std.mem.Allocator, pos: Position, border: BorderChar): !void;
    fn setBorderColor(_: auto, alloc: std.mem.Allocator, pos: Position, border: BorderAnsiBuf): !void;
    fn setPadding(_: auto, alloc: std.mem.Allocator, entity: Entity, pad: SidesIndent): !void;
    fn getPadding(pos: Position): SidesIndent;
    fn setPaddingColor(_: auto, alloc: std.mem.Allocator, entity: Entity, pad_clr: SidesOptAnsiBuf): !void;
    fn setMargin(_: auto, margin: SidesIndent);
    fn getMargin(): SidesIndent;
    fn setMarginColor(_: auto, margin_clr: SidesOptAnsiBuf);
    fn setMarginOffset(_: auto, offset: SidesOffset);
    fn setAlignmentHorizontal(_: auto, alloc: std.mem.Allocator, entity: Entity, align_h: AlignmentHorizontal): !void;
    fn setAlignmentVertical(_: auto, alloc: std.mem.Allocator, entity: Entity, align_v: AlignmentVertical): !void;
    fn setColumnSpan(_: auto, alloc: std.mem.Allocator, pos: Position, span: usize): !void;
    fn setRowSpan(_: auto, alloc: std.mem.Allocator, pos: Position, span: usize): !void;
    fn setTrimHorizontal(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn setTrimVertical(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn setLineAlignment(_: auto, alloc: std.mem.Allocator, entity: Entity, on: bool): !void;
    fn setJustification(_: auto, alloc: std.mem.Allocator, entity: Entity, c: u21): !void;
    fn setJustificationColor(_: auto, alloc: std.mem.Allocator, entity: Entity, c: ANSIBuf?): !void;
    fn insertHorizontalLine(_: auto, alloc: std.mem.Allocator, row: usize, line: HorizontalLineChar): !void;
    fn insertVerticalLine(_: auto, alloc: std.mem.Allocator, col: usize, line: VerticalLineChar): !void;
    fn setHorizontalChar(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void;
    fn setVerticalChar(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void;
    fn setHorizontalCharColor(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void;
    fn setVerticalCharColor(_: auto, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void;
}

export class CompactMultilineConfig {
    compact: CompactConfig,
    alignment_vertical: AlignmentVertical,
    formatting: Formatting,
    fn init(): CompactMultilineConfig;
    fn fromCompact(cfg: CompactConfig): CompactMultilineConfig;
    fn setBorders(_: auto, borders: BordersChar);
    fn getBorders(): BordersChar;
    fn setBordersColor(_: auto, clrs: BordersAnsiStr);
    fn getBordersColor(): BordersAnsiStr;
    fn setPadding(_: auto, pad: SidesIndent);
    fn getPadding(): SidesIndent;
    fn setPaddingColor(_: auto, pad_clr: SidesAnsiStr);
    fn getPaddingColor(): SidesAnsiStr;
    fn setMargin(_: auto, margin: SidesIndent);
    fn getMargin(): SidesIndent;
    fn setMarginColor(_: auto, margin_clr: SidesAnsiStr);
    fn getMarginColor(): SidesAnsiStr;
    fn setAlignmentHorizontal(_: auto, align_h: AlignmentHorizontal);
    fn getAlignmentHorizontal(): AlignmentHorizontal;
    fn setAlignmentVertical(_: auto, align_v: AlignmentVertical);
    fn getAlignmentVertical(): AlignmentVertical;
    fn setFormatting(_: auto, fmt: Formatting);
    fn getFormatting(): Formatting;
    fn toSpannedConfig(alloc: std.mem.Allocator): !SpannedConfig;
}

export class CompleteDimension {
    width: std.ArrayList(usize),
    height: std.ArrayList(usize),
    has_width_override: bool,
    has_height_override: bool,
    fn init(): CompleteDimension;
    fn default(): CompleteDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setWidths(_: auto, alloc: std.mem.Allocator, widths: &[]usize): !void;
    fn setHeights(_: auto, alloc: std.mem.Allocator, heights: &[]usize): !void;
    fn clearWidth(_: auto);
    fn clearHeight(_: auto);
    fn clear(_: auto);
    fn estimate(_: auto, alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !void;
    fn reestimate(_: auto, alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !void;
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
    fn getWidths(): &[]usize;
    fn getHeights(): &[]usize;
    fn view(): DimensionView;
    fn totalWidth(cfg: &SpannedConfig): usize;
    fn totalHeight(cfg: &SpannedConfig): usize;
}

export class ConstDimension {
    width: usize,
    height: usize,
    fn init(width: usize, height: usize): ConstDimension;
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
}

export enum DimensionValueTag {
    Exact,
    List
}

export class TableStaticDimension {
    width: DimensionValue,
    height: DimensionValue,
    fn exact(width: usize, height: usize): TableStaticDimension;
    fn fromSlices(alloc: std.mem.Allocator, widths: &[]usize, heights: &[]usize): !TableStaticDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
}

export class ZeroDimension {
    fn init(): ZeroDimension;
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
}

export enum DimensionPriority {
    First,
    Last,
    List
}

export class PoolTableDimension {
    width_priority: DimensionPriority,
    height_priority: DimensionPriority,
    row_widths: std.ArrayList(std.ArrayList(usize)),
    row_heights: std.ArrayList(usize),
    total_width: usize,
    fn init(): PoolTableDimension;
    fn withPriority(width_p: DimensionPriority, height_p: DimensionPriority): PoolTableDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn estimateJagged(_: auto, alloc: std.mem.Allocator, rows: &[]&[]&[]u8, pad_h: usize, pad_v: usize, has_vertical_sep: bool): !void;
    fn getCellWidth(row: usize, col: usize): usize;
    fn getRowHeight(row: usize): usize;
}

export class IndexRange {
    start: usize,
    end: usize?,
    inclusive: bool,
    step: usize,
    fn full(): IndexRange;
    fn range(start: usize, end: usize): IndexRange;
    fn rangeInclusive(start: usize, end: usize): IndexRange;
    fn from(start: usize): IndexRange;
    fn to(end: usize): IndexRange;
    fn toInclusive(end: usize): IndexRange;
    fn single(idx: usize): IndexRange;
    fn withStep(step: usize): IndexRange;
    fn resolveBounds(max_len: usize): struct { lo: usize, hi: usize };
    fn contains(idx: usize, max_len: usize): bool;
}

export enum RowsTag {
    All,
    First,
    Last,
    Single,
    Range
}

export enum ColumnsTag {
    All,
    First,
    Last,
    Single,
    Range
}

export class Cell {
    row: usize,
    col: usize,
    fn new(row: usize, col: usize): Cell;
    fn fromPosition(pos: Position): Cell;
    fn toPosition(): Position;
    fn toEntity(): Entity;
    fn toObject(): Object;
}

export class Segment {
    rows: IndexRange,
    cols: IndexRange,
    fn all(): Segment;
    fn new(rows: IndexRange, cols: IndexRange): Segment;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, count_rows: usize, count_cols: usize, out: &mut std.ArrayList(Entity)): !void;
}

export class FirstRow {
    fn init(): FirstRow;
    fn toObject(): Object;
}

export class LastRow {
    fn init(): LastRow;
    fn toObject(): Object;
}

export class FirstColumn {
    fn init(): FirstColumn;
    fn toObject(): Object;
}

export class LastColumn {
    fn init(): LastColumn;
    fn toObject(): Object;
}

export class Frame {
    fn init(): Frame;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, count_rows: usize, count_cols: usize, out: &mut std.ArrayList(Entity)): !void;
}

export class ByColumnName {
    name: &[]u8,
    fn new(name: &[]u8): ByColumnName;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, records: &VecRecords, out: &mut std.ArrayList(Entity)): !void;
}

export class ByCondition {
    predicate: CellPredicate,
    fn new(predicate: CellPredicate): ByCondition;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, records: &VecRecords, out: &mut std.ArrayList(Entity)): !void;
}

export enum ContentMatchKind {
    MaxWidth,
    MinWidth,
    MaxLines,
    MinLines,
    Empty,
    NonEmpty
}

export class ByContent {
    kind: ContentMatchKind,
    fn maxWidth(): ByContent;
    fn minWidth(): ByContent;
    fn maxLines(): ByContent;
    fn minLines(): ByContent;
    fn empty(): ByContent;
    fn nonEmpty(): ByContent;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, records: &VecRecords, out: &mut std.ArrayList(Entity)): !void;
}

export class ByValue {
    value: &[]u8,
    substring: bool,
    fn exact(value: &[]u8): ByValue;
    fn contains(value: &[]u8): ByValue;
    fn toObject(): Object;
    fn collectEntities(alloc: std.mem.Allocator, records: &VecRecords, out: &mut std.ArrayList(Entity)): !void;
}

export class Locator {
    fn byColumnName(name: &[]u8): Object;
    fn byCondition(predicate: CellPredicate): Object;
    fn byContent(kind: ContentMatchKind): Object;
    fn byValue(value: &[]u8): Object;
    fn bySubstring(value: &[]u8): Object;
}

export enum ObjectTag {
    Global,
    Rows,
    Columns,
    Cell,
    Segment,
    Frame,
    ByColumnName,
    ByCondition,
    ByContent,
    ByValue,
    Not,
    And,
    Or
}

export class IndexedHorizontalLine {
    index: usize,
    line: HorizontalLineChar,
}

export class IndexedVerticalLine {
    index: usize,
    line: VerticalLineChar,
}

export class HorizontalLine {
    inner: HorizontalLineChar,
    fn empty(): HorizontalLine;
    fn new(m: u21?, inter: u21?, l: u21?, r: u21?): HorizontalLine;
    fn full(m: u21, inter: u21, l: u21, r: u21): HorizontalLine;
    fn filled(c: u21): HorizontalLine;
    fn inherit(style: Style): HorizontalLine;
    fn main(c: u21): HorizontalLine;
    fn intersection(c: u21): HorizontalLine;
    fn left(c: u21): HorizontalLine;
    fn right(c: u21): HorizontalLine;
    fn removeMain(): HorizontalLine;
    fn removeIntersection(): HorizontalLine;
    fn removeLeft(): HorizontalLine;
    fn removeRight(): HorizontalLine;
    fn intoInner(): HorizontalLineChar;
}

export class VerticalLine {
    inner: VerticalLineChar,
    fn empty(): VerticalLine;
    fn new(m: u21?, inter: u21?, t: u21?, b: u21?): VerticalLine;
    fn full(m: u21, inter: u21, t: u21, b: u21): VerticalLine;
    fn filled(c: u21): VerticalLine;
    fn inherit(style: Style): VerticalLine;
    fn main(c: u21): VerticalLine;
    fn intersection(c: u21): VerticalLine;
    fn top(c: u21): VerticalLine;
    fn bottom(c: u21): VerticalLine;
    fn removeMain(): VerticalLine;
    fn removeIntersection(): VerticalLine;
    fn removeTop(): VerticalLine;
    fn removeBottom(): VerticalLine;
    fn intoInner(): VerticalLineChar;
}

export class Style {
    borders: BordersChar,
    horizontals: [MAX_STYLE_LINES]IndexedHorizontalLine,
    horizontals_len: usize,
    verticals: [MAX_STYLE_LINES]IndexedVerticalLine,
    verticals_len: usize,
    fn makeStyle(t_line: HorizontalLineChar, b_line: HorizontalLineChar, h_line: HorizontalLineChar, l_ch: u21?, r_ch: u21?, v_ch: u21?): Style;
    fn empty(): Style;
    fn blank(): Style;
    fn ascii(): Style;
    fn psql(): Style;
    fn markdown(): Style;
    fn modern(): Style;
    fn sharp(): Style;
    fn rounded(): Style;
    fn modernRounded(): Style;
    fn extended(): Style;
    fn dots(): Style;
    fn reStructuredText(): Style;
    fn asciiRounded(): Style;
    fn top(c: u21): Style;
    fn bottom(c: u21): Style;
    fn left(c: u21): Style;
    fn right(c: u21): Style;
    fn horizontal(c: u21): Style;
    fn vertical(c: u21): Style;
    fn cornerTopLeft(c: u21): Style;
    fn cornerTopRight(c: u21): Style;
    fn cornerBottomLeft(c: u21): Style;
    fn cornerBottomRight(c: u21): Style;
    fn intersectionTop(c: u21): Style;
    fn intersectionBottom(c: u21): Style;
    fn intersectionLeft(c: u21): Style;
    fn intersectionRight(c: u21): Style;
    fn intersection(c: u21): Style;
    fn lineTop(line: HorizontalLine): Style;
    fn lineBottom(line: HorizontalLine): Style;
    fn lineHorizontal(line: HorizontalLine): Style;
    fn lineVertical(line: VerticalLine): Style;
    fn withHorizontalLine(index: usize, line: HorizontalLineChar): Style;
    fn withVerticalLine(index: usize, line: VerticalLineChar): Style;
    fn removeTop(): Style;
    fn removeBottom(): Style;
    fn removeLeft(): Style;
    fn removeRight(): Style;
    fn removeHorizontal(): Style;
    fn removeVertical(): Style;
    fn removeFrame(): Style;
    fn removeIntersection(): Style;
    fn getBorders(): BordersChar;
    fn applyToSpanned(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
    fn apply(alloc: std.mem.Allocator, cfg: &mut ColoredConfig): !void;
}

export class RawStyle {
    borders: BordersChar,
    horizontals: std.AutoHashMapUnmanaged(usize, HorizontalLineChar),
    verticals: std.AutoHashMapUnmanaged(usize, VerticalLineChar),
    fn init(): RawStyle;
    fn fromStyle(alloc: std.mem.Allocator, style: Style): !RawStyle;
    fn fromBorders(borders: BordersChar): RawStyle;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setTop(_: auto, c: u21?);
    fn setBottom(_: auto, c: u21?);
    fn setLeft(_: auto, c: u21?);
    fn setRight(_: auto, c: u21?);
    fn setHorizontal(_: auto, c: u21?);
    fn setVertical(_: auto, c: u21?);
    fn setIntersection(_: auto, c: u21?);
    fn setHorizontalLine(_: auto, alloc: std.mem.Allocator, row: usize, line: HorizontalLineChar): !void;
    fn setVerticalLine(_: auto, alloc: std.mem.Allocator, col: usize, line: VerticalLineChar): !void;
    fn removeHorizontals(_: auto);
    fn removeVerticals(_: auto);
    fn apply(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export class TableBorder {
    chars: BorderChar,
    colors: BorderAnsiBuf,
    has_colors: bool,
    fn empty(): TableBorder;
    fn filled(c: u21): TableBorder;
    fn full(t: u21, b: u21, l: u21, r: u21, tl: u21, tr: u21, bl: u21, br: u21): TableBorder;
    fn inherit(style: Style): TableBorder;
    fn top(c: u21): TableBorder;
    fn bottom(c: u21): TableBorder;
    fn left(c: u21): TableBorder;
    fn right(c: u21): TableBorder;
    fn cornerTopLeft(c: u21): TableBorder;
    fn cornerTopRight(c: u21): TableBorder;
    fn cornerBottomLeft(c: u21): TableBorder;
    fn cornerBottomRight(c: u21): TableBorder;
    fn color(border_colors: BorderAnsiBuf): TableBorder;
    fn applyCell(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, pos: Position): !void;
}

export enum LineOrientation {
    Horizontal,
    Vertical
}

export class LineChar {
    c: u21,
    offset: Offset,
    orientation: LineOrientation,
    line: usize,
    column: usize,
    fn horizontal(c: u21, row: usize, offset: Offset): LineChar;
    fn vertical(c: u21, col: usize, offset: Offset): LineChar;
    fn apply(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export class LineText {
    text: &[]u8,
    line: usize,
    offset: Offset,
    orientation: LineOrientation,
    color: ANSIBuf?,
    fn horizontal(text: &[]u8, row: usize): LineText;
    fn vertical(text: &[]u8, col: usize): LineText;
    fn withOffset(offset: Offset): LineText;
    fn withColor(color: ANSIBuf): LineText;
    fn apply(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export class BorderSpanCorrection {
    fn apply(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, count_rows: usize, count_cols: usize): !void;
}

export enum StylePreset {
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
    AsciiRounded
}

export class ColoredHorizontalLine {
    chars: HorizontalLineChar,
    colors: HorizontalLineAnsiBuf,
    fn empty(): ColoredHorizontalLine;
    fn fromLine(line: HorizontalLine): ColoredHorizontalLine;
    fn full(m: u21, inter: u21, l: u21, r: u21, clr: Color): ColoredHorizontalLine;
    fn colorAll(clr: Color): ColoredHorizontalLine;
    fn colorMain(clr: Color): ColoredHorizontalLine;
    fn colorIntersection(clr: Color): ColoredHorizontalLine;
    fn colorLeft(clr: Color): ColoredHorizontalLine;
    fn colorRight(clr: Color): ColoredHorizontalLine;
    fn applyRow(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, row: usize): !void;
}

export class ColoredVerticalLine {
    chars: VerticalLineChar,
    colors: VerticalLineAnsiBuf,
    fn empty(): ColoredVerticalLine;
    fn fromLine(line: VerticalLine): ColoredVerticalLine;
    fn full(m: u21, inter: u21, t: u21, b: u21, clr: Color): ColoredVerticalLine;
    fn colorAll(clr: Color): ColoredVerticalLine;
    fn colorMain(clr: Color): ColoredVerticalLine;
    fn colorIntersection(clr: Color): ColoredVerticalLine;
    fn colorTop(clr: Color): ColoredVerticalLine;
    fn colorBottom(clr: Color): ColoredVerticalLine;
    fn applyColumn(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, col: usize): !void;
}

export class StyleModifier {
    base: Style,
    border_colors: BordersAnsiBuf,
    has_colors: bool,
    extra_horizontals: std.ArrayList(struct { row: usize, line: ColoredHorizontalLine }),
    extra_verticals: std.ArrayList(struct { col: usize, line: ColoredVerticalLine }),
    fn fromStyle(s: Style): StyleModifier;
    fn fromPreset(preset: StylePreset): StyleModifier;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn frame(_: auto, b: TableBorder): &mut StyleModifier;
    fn removeCorners(_: auto): &mut StyleModifier;
    fn removeAllIntersections(_: auto): &mut StyleModifier;
    fn colorAll(_: auto, clr: Color): &mut StyleModifier;
    fn colorFrame(_: auto, clr: Color): &mut StyleModifier;
    fn colorInner(_: auto, clr: Color): &mut StyleModifier;
    fn addHorizontalLine(_: auto, alloc: std.mem.Allocator, row: usize, line: ColoredHorizontalLine): !&mut StyleModifier;
    fn addVerticalLine(_: auto, alloc: std.mem.Allocator, col: usize, line: ColoredVerticalLine): !&mut StyleModifier;
    fn merge(_: auto, other: Style): &mut StyleModifier;
    fn apply(alloc: std.mem.Allocator, cfg: &mut ColoredConfig): !void;
}

export class BorderLabel {
    text: &[]u8,
    row_line: usize,
    col_index: usize?,
    alignment: AlignmentHorizontal,
    color: Color?,
    padding: usize,
    fn top(text: &[]u8): BorderLabel;
    fn onRow(row_line: usize, text: &[]u8): BorderLabel;
    fn inColumn(col: usize): BorderLabel;
    fn setAlignment(a: AlignmentHorizontal): BorderLabel;
    fn colored(clr: Color): BorderLabel;
    fn pad(p: usize): BorderLabel;
    fn apply(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, col_widths: &[]usize): !void;
}

export enum BoxFamily {
    Ascii,
    Light,
    Heavy,
    Double,
    Rounded
}

export fn bordersEqual(a: BordersChar, b: BordersChar): bool;
export enum AlignmentTag {
    Horizontal,
    Vertical
}

export class Padding {
    sides: SidesIndent,
    fn new(l: usize, r: usize, t: usize, b: usize): Padding;
    fn zero(): Padding;
    fn default(): Padding;
    fn filled(size: usize, ch: u21): Padding;
    fn fill(l: u21, r: u21, t: u21, b: u21): Padding;
    fn left(size: usize): Padding;
    fn right(size: usize): Padding;
    fn top(size: usize): Padding;
    fn bottom(size: usize): Padding;
    fn intoSides(): SidesIndent;
    fn applyEntity(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, entity: Entity): !void;
    fn applyGlobal(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export class PaddingColor {
    sides: SidesOptAnsiBuf,
    fn empty(): PaddingColor;
    fn new(l: ANSIBuf?, r: ANSIBuf?, t: ANSIBuf?, b: ANSIBuf?): PaddingColor;
    fn filled(color: ANSIBuf): PaddingColor;
    fn left(color: ANSIBuf): PaddingColor;
    fn right(color: ANSIBuf): PaddingColor;
    fn top(color: ANSIBuf): PaddingColor;
    fn bottom(color: ANSIBuf): PaddingColor;
    fn intoSides(): SidesOptAnsiBuf;
    fn toSidesAnsiStr(): SidesAnsiStr;
    fn applyEntity(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, entity: Entity): !void;
    fn applyGlobal(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export enum PaddingExpand {
    Horizontal,
    Vertical
}

export class Margin {
    sides: SidesIndent,
    offsets: SidesOffset,
    fn new(l: usize, r: usize, t: usize, b: usize): Margin;
    fn zero(): Margin;
    fn fill(l: u21, r: u21, t: u21, b: u21): Margin;
    fn left(size: usize): Margin;
    fn right(size: usize): Margin;
    fn top(size: usize): Margin;
    fn bottom(size: usize): Margin;
    fn offset(l: Offset, r: Offset, t: Offset, b: Offset): Margin;
    fn intoSides(): SidesIndent;
    fn apply(cfg: &mut SpannedConfig);
}

export class MarginColor {
    sides: SidesOptAnsiBuf,
    fn empty(): MarginColor;
    fn new(l: ANSIBuf?, r: ANSIBuf?, t: ANSIBuf?, b: ANSIBuf?): MarginColor;
    fn filled(color: ANSIBuf): MarginColor;
    fn left(color: ANSIBuf): MarginColor;
    fn right(color: ANSIBuf): MarginColor;
    fn top(color: ANSIBuf): MarginColor;
    fn bottom(color: ANSIBuf): MarginColor;
    fn intoSides(): SidesOptAnsiBuf;
    fn toSidesAnsiStr(): SidesAnsiStr;
    fn apply(cfg: &mut SpannedConfig);
}

export class Color {
    inner: ANSIBuf,
    fn empty(): Color;
    fn fromStatic(prefix: &[]u8): Color;
    fn new(prefix: &[]u8, suffix: &[]u8): Color;
    fn newOwned(alloc: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): !Color;
    fn rgbFg(alloc: std.mem.Allocator, r: u8, g: u8, b: u8): !Color;
    fn rgbBg(alloc: std.mem.Allocator, r: u8, g: u8, b: u8): !Color;
    fn fg256(alloc: std.mem.Allocator, code: u8): !Color;
    fn bg256(alloc: std.mem.Allocator, code: u8): !Color;
    fn combine(alloc: std.mem.Allocator, other: Color): !Color;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Color;
    fn isEmpty(): bool;
    fn getPrefix(): &[]u8;
    fn getSuffix(): &[]u8;
    fn toAnsiStr(): ANSIStr;
    fn toAnsiBuf(): ANSIBuf;
    fn colorize(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
    fn applyEntity(alloc: std.mem.Allocator, cfg: &mut ColoredConfig, entity: Entity): !void;
    fn applyGlobal(alloc: std.mem.Allocator, cfg: &mut ColoredConfig): !void;
}

export class BorderColor {
    inner: BorderAnsiBuf,
    fn empty(): BorderColor;
    fn filled(color: Color): BorderColor;
    fn new(t: Color?, b: Color?, l: Color?, r: Color?, tl: Color?, tr: Color?, bl: Color?, br: Color?): BorderColor;
    fn top(color: Color): BorderColor;
    fn bottom(color: Color): BorderColor;
    fn left(color: Color): BorderColor;
    fn right(color: Color): BorderColor;
    fn cornerTopLeft(color: Color): BorderColor;
    fn cornerTopRight(color: Color): BorderColor;
    fn cornerBottomLeft(color: Color): BorderColor;
    fn cornerBottomRight(color: Color): BorderColor;
    fn intoInner(): BorderAnsiBuf;
    fn toBordersAnsiBuf(): BordersAnsiBuf;
    fn toBordersAnsiStr(): BordersAnsiStr;
    fn applyCell(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, pos: Position): !void;
    fn applyGlobal(cfg: &mut SpannedConfig);
}

export enum ColorizationKind {
    Exact,
    Rows,
    Columns,
    Chess
}

export class Colorization {
    kind: ColorizationKind,
    colors: &[]Color,
    target: Object,
    chess_white: Color,
    chess_black: Color,
    fn exact(colors: &[]Color, target: Object): Colorization;
    fn rows(colors: &[]Color): Colorization;
    fn columns(colors: &[]Color): Colorization;
    fn chess(white: Color, black: Color): Colorization;
    fn apply(alloc: std.mem.Allocator, records: &VecRecords, cfg: &mut ColoredConfig): !void;
}

export class Rgb {
    r: u8,
    g: u8,
    b: u8,
    fn init(r: u8, g: u8, b: u8): Rgb;
    fn fromHex(hex: &[]u8): Rgb?;
    fn fromHsl(h_deg: f64, s_in: f64, l_in: f64): Rgb;
    fn lerp(other: Rgb, t_in: f64): Rgb;
    fn toAnsi256(): u8;
    fn luminance(): u8;
    fn toFgColor(alloc: std.mem.Allocator): !Color;
    fn toBgColor(alloc: std.mem.Allocator): !Color;
    fn toFg256Color(alloc: std.mem.Allocator): !Color;
    fn toBg256Color(alloc: std.mem.Allocator): !Color;
}

export fn namedRgb(name: &[]u8): Rgb?;
export class AnsiStyleBuilder {
    fg_rgb: Rgb?,
    bg_rgb: Rgb?,
    fg_code: u8?,
    bg_code: u8?,
    is_bold: bool,
    is_dim: bool,
    is_italic: bool,
    is_underline: bool,
    is_blink: bool,
    is_reverse: bool,
    is_strike: bool,
    fn init(): AnsiStyleBuilder;
    fn fgRgb(r: u8, g: u8, b: u8): AnsiStyleBuilder;
    fn bgRgb(r: u8, g: u8, b: u8): AnsiStyleBuilder;
    fn fg256(code: u8): AnsiStyleBuilder;
    fn bg256(code: u8): AnsiStyleBuilder;
    fn bold(): AnsiStyleBuilder;
    fn dim(): AnsiStyleBuilder;
    fn italic(): AnsiStyleBuilder;
    fn underline(): AnsiStyleBuilder;
    fn blink(): AnsiStyleBuilder;
    fn reverse(): AnsiStyleBuilder;
    fn strike(): AnsiStyleBuilder;
    fn build(alloc: std.mem.Allocator): !Color;
}

export class ColorPalette {
    name: &[]u8,
    header_fg: Rgb,
    row_even_fg: Rgb,
    row_odd_fg: Rgb,
    border_fg: Rgb,
    fn nord(): ColorPalette;
    fn dracula(): ColorPalette;
    fn solarizedDark(): ColorPalette;
    fn gruvbox(): ColorPalette;
    fn monokai(): ColorPalette;
    fn apply(alloc: std.mem.Allocator, records: &VecRecords, cfg: &mut ColoredConfig): !void;
}

export enum GradientAxis {
    Rows,
    Columns
}

export class GradientColorization {
    start: Rgb,
    end: Rgb,
    axis: GradientAxis,
    fn rows(start: Rgb, end: Rgb): GradientColorization;
    fn columns(start: Rgb, end: Rgb): GradientColorization;
    fn apply(alloc: std.mem.Allocator, records: &VecRecords, cfg: &mut ColoredConfig): !void;
}

export enum BorderCorrection {
    Span,
    None
}

export class Theme {
    style: Style,
    border_color: BorderColor?,
    text_color: Color?,
    alignment_h: AlignmentHorizontal?,
    alignment_v: AlignmentVertical?,
    padding: Padding?,
    margin: Margin?,
    border_correction: BorderCorrection,
    fn fromStyle(style: Style): Theme;
    fn default(): Theme;
    fn setBorders(_: auto, borders: BordersChar);
    fn getBorders(): BordersChar;
    fn insertHorizontalLine(_: auto, row: usize, line: HorizontalLineChar);
    fn insertVerticalLine(_: auto, col: usize, line: VerticalLineChar);
    fn removeHorizontalLines(_: auto);
    fn removeVerticalLines(_: auto);
    fn setBorderColor(_: auto, bc: BorderColor);
    fn setTextColor(_: auto, clr: Color);
    fn setAlignmentHorizontal(_: auto, a: AlignmentHorizontal);
    fn setAlignmentVertical(_: auto, a: AlignmentVertical);
    fn setPadding(_: auto, p: Padding);
    fn setMargin(_: auto, m: Margin);
    fn setBorderCorrection(_: auto, bc: BorderCorrection);
    fn apply(alloc: std.mem.Allocator, records: &VecRecords, cfg: &mut ColoredConfig): !void;
}

export class ColumnNames {
    names: &[]&[]u8,
    use_first_row: bool,
    line: usize,
    alignment: AlignmentHorizontal,
    color: Color?,
    fn new(names: &[]&[]u8): ColumnNames;
    fn fromHeader(): ColumnNames;
    fn setLine(line: usize): ColumnNames;
    fn setAlignment(alignment: AlignmentHorizontal): ColumnNames;
    fn setColor(color: Color): ColumnNames;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig, col_widths: &[]usize): !void;
}

export class RowNames {
    names: &[]&[]u8,
    use_first_column: bool,
    line: usize,
    alignment: AlignmentVertical,
    color: Color?,
    fn new(names: &[]&[]u8): RowNames;
    fn fromFirstColumn(): RowNames;
    fn setLine(line: usize): RowNames;
    fn setAlignment(alignment: AlignmentVertical): RowNames;
    fn setColor(color: Color): RowNames;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig, row_heights: &[]usize): !void;
}

export class Layout {
    text: &[]u8,
    alignment: AlignmentHorizontal,
    is_footer: bool,
    fn header(text: &[]u8): Layout;
    fn footer(text: &[]u8): Layout;
    fn setAlignment(alignment: AlignmentHorizontal): Layout;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig): !void;
}

export class ThemePresets {
    fn githubMarkdown(): Theme;
    fn postgresPsql(): Theme;
    fn mysqlCli(): Theme;
    fn sqliteBox(): Theme;
    fn sqliteColumn(): Theme;
    fn minimalBorderless(): Theme;
    fn compactRounded(): Theme;
    fn doubleFrame(): Theme;
    fn heavyFrame(): Theme;
    fn dashboardCard(): Theme;
    fn financialReport(): Theme;
    fn applyZebraModern(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export class SpanBorderSolver {
    family: BoxFamily,
    fn init(family: BoxFamily): SpanBorderSolver;
    fn ownerOf(cfg: &SpannedConfig, r: usize, c: usize): Position;
    fn hasVerticalEdge(cfg: &SpannedConfig, r: usize, c: usize, n_rows: usize, n_cols: usize): bool;
    fn hasHorizontalEdge(cfg: &SpannedConfig, r: usize, c: usize, n_rows: usize, n_cols: usize): bool;
    fn solve(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, n_rows: usize, n_cols: usize): !void;
}

export enum TrimStrategy {
    Horizontal,
    Vertical,
    Both,
    None
}

export enum AlignmentStrategy {
    PerCell,
    PerLine
}

export class TabSize {
    size: usize,
    fn new(size: usize): TabSize;
    fn default(): TabSize;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, pos: Position): !void;
    fn applyAll(alloc: std.mem.Allocator, records: &mut ResizableRecords): !void;
    fn applyObject(alloc: std.mem.Allocator, records: &mut ResizableRecords, target: Object): !void;
}

export enum CharsetKind {
    Clean,
    Utf8
}

export class Charset {
    kind: CharsetKind,
    fn clean(): Charset;
    fn utf8(): Charset;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, pos: Position): !void;
    fn applyAll(alloc: std.mem.Allocator, records: &mut ResizableRecords): !void;
}

export fn normalizeUtf8(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export class UTF8 {
    fn clean(): Charset;
    fn isValid(s: &[]u8): bool;
    fn normalize(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
}

export class Justification {
    fill: u21,
    color: Color?,
    fn new(c: u21): Justification;
    fn default(): Justification;
    fn colored(c: u21, clr: Color): Justification;
    fn withColor(clr: Color): Justification;
    fn applyEntity(alloc: std.mem.Allocator, cfg: &mut SpannedConfig, entity: Entity): !void;
    fn applyGlobal(alloc: std.mem.Allocator, cfg: &mut SpannedConfig): !void;
}

export enum FormatTag {
    ContentFn,
    PositionedFn,
    Prefix,
    Suffix,
    PrefixSuffix,
    Replace,
    Uppercase,
    Lowercase,
    TrimWhitespace,
    Constant
}

export class PrefixSuffixPair {
    prefix: &[]u8,
    suffix: &[]u8,
}

export class ReplacePair {
    needle: &[]u8,
    replacement: &[]u8,
}

export enum MeasurementTag {
    Exact,
    Percent,
    Min,
    Max
}

export enum PeakerKind {
    None,
    Max,
    Min,
    Left,
    Right
}

export class Peaker {
    kind: PeakerKind,
    cursor: usize,
    left_to_right: bool,
    fn none(): Peaker;
    fn max(left_to_right: bool): Peaker;
    fn min(left_to_right: bool): Peaker;
    fn left(): Peaker;
    fn right(): Peaker;
    fn peakShrink(_: auto, values: &[]usize, min_values: &[]usize): usize?;
    fn peakGrow(_: auto, values: &[]usize): usize?;
    fn shrinkValues(_: auto, values: []usize, min_values: &[]usize, amount: usize): usize;
    fn growValues(_: auto, values: []usize, amount: usize): usize;
}

export class Priority {
    fn none(): Peaker;
    fn max(left_to_right: bool): Peaker;
    fn min(left_to_right: bool): Peaker;
    fn left(): Peaker;
    fn right(): Peaker;
}

export class Truncate {
    width: Measurement,
    suffix: &[]u8,
    suffix_limit: bool,
    suffix_color: Color?,
    priority: Peaker,
    fn new(w: usize): Truncate;
    fn withMeasurement(m: Measurement): Truncate;
    fn suffixStr(s: &[]u8): Truncate;
    fn suffixLimit(limit: bool): Truncate;
    fn suffixColor(clr: Color): Truncate;
    fn setPriority(p: Peaker): Truncate;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, pos: Position): !void;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class Wrap {
    width: Measurement,
    keep_words: bool,
    priority: Peaker,
    fn new(w: usize): Wrap;
    fn withMeasurement(m: Measurement): Wrap;
    fn keepWords(on: bool): Wrap;
    fn setPriority(p: Peaker): Wrap;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, pos: Position): !void;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class MinWidth {
    width: Measurement,
    fill: u21?,
    priority: Peaker,
    fn new(w: usize): MinWidth;
    fn withMeasurement(m: Measurement): MinWidth;
    fn fillWith(c: u21): MinWidth;
    fn setPriority(p: Peaker): MinWidth;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig, dims: &mut CompleteDimension): !void;
    fn applyColumn(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig, dims: &mut CompleteDimension, col: usize): !void;
}

export class Justify {
    width: Measurement,
    fn new(w: usize): Justify;
    fn max(): Justify;
    fn min(): Justify;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class WidthList {
    widths: &[]usize,
    fn new(widths: &[]usize): WidthList;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export enum WidthTag {
    Wrap,
    Truncate,
    Increase,
    Justify,
    List
}

export class AnsiWrapState {
    active_prefix: std.ArrayList(u8),
    in_osc8: bool,
    osc8_open: std.ArrayList(u8),
    fn init(): AnsiWrapState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isActive(): bool;
    fn feedSequence(_: auto, alloc: std.mem.Allocator, seq: &[]u8): !void;
    fn writeLineClose(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn writeLineReopen(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn currentPrefix(): &[]u8;
}

export class WrapOptions {
    max_width: usize,
    keep_words: bool,
    break_hyphens: bool,
    trim_leading_spaces: bool,
    preserve_ansi: bool,
    fn init(max_width: usize): WrapOptions;
    fn hard(max_width: usize): WrapOptions;
}

export fn isCjkBreakable(cp: u21): bool;
export fn wrapTextAdvanced(alloc: std.mem.Allocator, text: &[]u8, opts: WrapOptions): ![]u8;
export fn truncateTryColor(alloc: std.mem.Allocator, text: &[]u8, max_width: usize, suffix: &[]u8, try_color: bool): ![]u8;
export class TableWidthBudget {
    total_width: usize,
    border_width: usize,
    margin_width: usize,
    padding_width: usize,
    content_width: usize,
    min_feasible_width: usize,
    fn analyze(alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !TableWidthBudget;
    fn canFit(target_width: usize): bool;
    fn overflowBy(target_width: usize): usize;
}

export fn scaleWidthsProportionally(alloc: std.mem.Allocator, widths: &[]usize, min_widths: &[]usize, target_sum: usize): ![]usize;
export class CellHeightIncrease {
    height: Measurement,
    fn new(h: usize): CellHeightIncrease;
    fn withMeasurement(m: Measurement): CellHeightIncrease;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, pos: Position): !void;
}

export class CellHeightLimit {
    height: Measurement,
    fn new(h: usize): CellHeightLimit;
    fn withMeasurement(m: Measurement): CellHeightLimit;
    fn applyCell(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, pos: Position): !void;
}

export class TableHeightIncrease {
    height: Measurement,
    priority: Peaker,
    fn new(h: usize): TableHeightIncrease;
    fn withMeasurement(m: Measurement): TableHeightIncrease;
    fn setPriority(p: Peaker): TableHeightIncrease;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class TableHeightLimit {
    height: Measurement,
    priority: Peaker,
    fn new(h: usize): TableHeightLimit;
    fn withMeasurement(m: Measurement): TableHeightLimit;
    fn setPriority(p: Peaker): TableHeightLimit;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class HeightList {
    heights: &[]usize,
    fn new(heights: &[]usize): HeightList;
    fn applyTable(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &SpannedConfig, dims: &mut CompleteDimension): !void;
}

export enum HeightTag {
    Increase,
    Limit,
    List,
    CellIncrease,
    CellLimit
}

export enum SpanTag {
    Column,
    Row
}

export enum CellOptionTag {
    Alignment,
    Padding,
    PaddingColor,
    Color,
    Border,
    BorderColor,
    Format,
    Width,
    Height,
    Span,
    TrimStrategy,
    AlignmentStrategy,
    Justification,
    TabSize
}

export class Modify {
    target: Object,
    option: CellOption,
    fn new(target: Object, option: CellOption): Modify;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut ColoredConfig, dims: &mut CompleteDimension): !void;
}

export enum MergeDirection {
    Horizontal,
    Vertical
}

export class Merge {
    direction: MergeDirection,
    range: IndexRange,
    fn horizontal(): Merge;
    fn vertical(): Merge;
    fn withRange(rng: IndexRange): Merge;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig): !void;
}

export enum Rotate {
    Left,
    Right,
    Top,
    Bottom
}

export enum ReverseAxis {
    Rows,
    Columns
}

export class Reverse {
    axis: ReverseAxis,
    start: usize,
    fn rows(start: usize): Reverse;
    fn columns(start: usize): Reverse;
    fn apply(records: &mut ResizableRecords, dims: &mut CompleteDimension);
}

export enum RemoveAxis {
    Row,
    Column
}

export class Remove {
    axis: RemoveAxis,
    target: Object,
    fn row(target: Object): Remove;
    fn column(target: Object): Remove;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export class Disable {
    inner: Remove,
    fn row(target: Object): Disable;
    fn column(target: Object): Disable;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export class Extract {
    rows: IndexRange,
    cols: IndexRange,
    fn rowsOnly(r: IndexRange): Extract;
    fn columnsOnly(c: IndexRange): Extract;
    fn segment(r: IndexRange, c: IndexRange): Extract;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export enum ConcatDirection {
    Horizontal,
    Vertical
}

export class Concat {
    direction: ConcatDirection,
    other: &ResizableRecords,
    default_cell: &[]u8,
    fn horizontal(other: &ResizableRecords): Concat;
    fn vertical(other: &ResizableRecords): Concat;
    fn defaultCell(cell_text: &[]u8): Concat;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export class Dup {
    dst: Object,
    src: Object,
    fn new(dst: Object, src: Object): Dup;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export enum SplitBehavior {
    Concat,
    Zip,
    Retain,
    Clean
}

export enum SplitAxis {
    Column,
    Row
}

export class Split {
    axis: SplitAxis,
    index: usize,
    behavior: SplitBehavior,
    fn column(index: usize): Split;
    fn row(index: usize): Split;
    fn concat(): Split;
    fn zip(): Split;
    fn retain(): Split;
    fn clean(): Split;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, dims: &mut CompleteDimension): !void;
}

export class Highlight {
    target: Object,
    border: BorderChar?,
    border_color: BorderColor?,
    fn new(target: Object): Highlight;
    fn outline(target: Object, c: u21): Highlight;
    fn color(target: Object, bc: BorderColor): Highlight;
    fn withBorder(b: BorderChar): Highlight;
    fn withBorderColor(bc: BorderColor): Highlight;
    fn apply(alloc: std.mem.Allocator, records: &VecRecords, cfg: &mut SpannedConfig): !void;
}

export enum ShadowSide {
    Top,
    Bottom,
    Left,
    Right
}

export class Shadow {
    size: usize,
    fill: u21,
    color: Color?,
    side_v: ShadowSide,
    side_h: ShadowSide,
    offset_v: usize,
    offset_h: usize,
    fn new(size: usize): Shadow;
    fn setSize(size: usize): Shadow;
    fn setFill(c: u21): Shadow;
    fn setColor(clr: Color): Shadow;
    fn setOffset(offset: usize): Shadow;
    fn setOffsetVertical(offset: usize): Shadow;
    fn setDirection(vertical: ShadowSide, horizontal: ShadowSide): Shadow;
    fn apply(cfg: &mut SpannedConfig);
}

export enum PanelKind {
    Header,
    Footer,
    Horizontal,
    Vertical
}

export class Panel {
    kind: PanelKind,
    text: &[]u8,
    index: usize,
    width_override: usize?,
    alignment_h: AlignmentHorizontal?,
    alignment_v: AlignmentVertical?,
    fn header(text: &[]u8): Panel;
    fn footer(text: &[]u8): Panel;
    fn horizontal(row_index: usize, text: &[]u8): Panel;
    fn vertical(col_index: usize, text: &[]u8): Panel;
    fn width(w: usize): Panel;
    fn alignHorizontal(a: AlignmentHorizontal): Panel;
    fn alignVertical(a: AlignmentVertical): Panel;
    fn apply(alloc: std.mem.Allocator, records: &mut ResizableRecords, cfg: &mut SpannedConfig, dims: &mut CompleteDimension): !void;
}

export class PoolRow {
    cells: std.ArrayList([]u8),
    fn init(): PoolRow;
    fn fromSlices(alloc: std.mem.Allocator, items: &[]&[]u8): !PoolRow;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, text: &[]u8): !void;
    fn len(): usize;
}

export class PoolTableConfig {
    borders: BordersChar,
    padding: SidesIndent,
    margin: SidesIndent,
    alignment_h: AlignmentHorizontal,
    alignment_v: AlignmentVertical,
    width_priority: DimensionPriority,
    height_priority: DimensionPriority,
    min_width: usize,
    fn default(): PoolTableConfig;
}

export class PoolTable {
    rows: std.ArrayList(PoolRow),
    cfg: PoolTableConfig,
    fn empty(): PoolTable;
    fn fromRows(alloc: std.mem.Allocator, input_rows: &[]&[]&[]u8): !PoolTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushRow(_: auto, alloc: std.mem.Allocator, cells: &[]&[]u8): !void;
    fn pushRowSingle(_: auto, alloc: std.mem.Allocator, text: &[]u8): !void;
    fn countRows(): usize;
    fn isEmpty(): bool;
    fn withStyle(_: auto, style: Style): &mut PoolTable;
    fn withBorders(_: auto, borders: BordersChar): &mut PoolTable;
    fn withPadding(_: auto, pad: Padding): &mut PoolTable;
    fn withMargin(_: auto, m: Margin): &mut PoolTable;
    fn withAlignment(_: auto, a: Alignment): &mut PoolTable;
    fn withWidthPriority(_: auto, p: DimensionPriority): &mut PoolTable;
    fn withMinWidth(_: auto, w: usize): &mut PoolTable;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn fmt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class PoolCellStyle {
    align_h: AlignmentHorizontal?,
    align_v: AlignmentVertical?,
    color: Color?,
    padding: SidesIndent?,
    fn default(): PoolCellStyle;
    fn withAlignHorizontal(a: AlignmentHorizontal): PoolCellStyle;
    fn withAlignVertical(a: AlignmentVertical): PoolCellStyle;
    fn withColor(c: Color): PoolCellStyle;
    fn withPadding(p: Padding): PoolCellStyle;
}

export class StyledPoolCell {
    text: []u8,
    style: PoolCellStyle,
    fn init(alloc: std.mem.Allocator, text: &[]u8): !StyledPoolCell;
    fn initStyled(alloc: std.mem.Allocator, text: &[]u8, st: PoolCellStyle): !StyledPoolCell;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setText(_: auto, alloc: std.mem.Allocator, new_text: &[]u8): !void;
}

export class StyledPoolRow {
    cells: std.ArrayList(StyledPoolCell),
    row_color: Color?,
    row_align_h: AlignmentHorizontal?,
    row_align_v: AlignmentVertical?,
    min_height: usize,
    fn init(): StyledPoolRow;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, text: &[]u8): !void;
    fn pushStyled(_: auto, alloc: std.mem.Allocator, text: &[]u8, st: PoolCellStyle): !void;
    fn len(): usize;
}

export class PoolLayoutMetrics {
    row_widths: std.ArrayList(std.ArrayList(usize)),
    row_heights: std.ArrayList(usize),
    inner_width: usize,
    total_width: usize,
    total_height: usize,
    fn init(): PoolLayoutMetrics;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StyledPoolTable {
    rows: std.ArrayList(StyledPoolRow),
    cfg: PoolTableConfig,
    border_color: Color?,
    box_family: BoxFamily,
    fn empty(): StyledPoolTable;
    fn fromPoolTable(alloc: std.mem.Allocator, pt: &PoolTable): !StyledPoolTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn countRows(): usize;
    fn isEmpty(): bool;
    fn pushRow(_: auto, alloc: std.mem.Allocator, cells: &[]&[]u8): !&mut StyledPoolTable;
    fn pushBanner(_: auto, alloc: std.mem.Allocator, text: &[]u8, align_h: AlignmentHorizontal, clr: Color?): !&mut StyledPoolTable;
    fn insertTitle(_: auto, alloc: std.mem.Allocator, text: &[]u8, clr: Color?): !&mut StyledPoolTable;
    fn pushFooter(_: auto, alloc: std.mem.Allocator, text: &[]u8, clr: Color?): !&mut StyledPoolTable;
    fn withStyle(_: auto, style: Style): &mut StyledPoolTable;
    fn withPreset(_: auto, preset: StylePreset): &mut StyledPoolTable;
    fn withBoxFamily(_: auto, family: BoxFamily): &mut StyledPoolTable;
    fn withBorderColor(_: auto, clr: Color): &mut StyledPoolTable;
    fn withPadding(_: auto, p: Padding): &mut StyledPoolTable;
    fn withMargin(_: auto, m: Margin): &mut StyledPoolTable;
    fn withAlignment(_: auto, a: Alignment): &mut StyledPoolTable;
    fn withWidthPriority(_: auto, p: DimensionPriority): &mut StyledPoolTable;
    fn withMinWidth(_: auto, w: usize): &mut StyledPoolTable;
    fn setRowColor(_: auto, row_idx: usize, clr: Color): &mut StyledPoolTable;
    fn setRowAlignment(_: auto, row_idx: usize, a: AlignmentHorizontal): &mut StyledPoolTable;
    fn setCellColor(_: auto, row_idx: usize, col_idx: usize, clr: Color): &mut StyledPoolTable;
    fn setCellAlignment(_: auto, row_idx: usize, col_idx: usize, a: AlignmentHorizontal): &mut StyledPoolTable;
    fn concatVertical(_: auto, alloc: std.mem.Allocator, other: &StyledPoolTable): !&mut StyledPoolTable;
    fn wrapCells(_: auto, alloc: std.mem.Allocator, max_cell_w: usize, keep_words: bool): !&mut StyledPoolTable;
    fn truncateCells(_: auto, alloc: std.mem.Allocator, max_cell_w: usize, suffix: &[]u8): !&mut StyledPoolTable;
    fn computeLayout(alloc: std.mem.Allocator): !PoolLayoutMetrics;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn fmt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export enum TableOptionTag {
    Style,
    RawStyle,
    BorderSpanCorrection,
    BorderCorrection,
    Alignment,
    Padding,
    PaddingColor,
    PaddingExpand,
    Margin,
    MarginColor,
    Color,
    BorderColor,
    Colorization,
    Theme,
    Layout,
    LineChar,
    LineText,
    TrimStrategy,
    AlignmentStrategy,
    TabSize,
    Charset,
    Justification,
    Width,
    Height,
    Modify,
    Merge,
    Rotate,
    Reverse,
    Remove,
    Disable,
    Extract,
    Concat,
    Dup,
    Split,
    Highlight,
    Shadow,
    Panel
}

export class Table {
    records: ResizableRecords,
    cfg: ColoredConfig,
    dims: CompleteDimension,
    fn empty(alloc: std.mem.Allocator): !Table;
    fn fromRows(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !Table;
    fn fromRecords(alloc: std.mem.Allocator, records: ResizableRecords): !Table;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn countRows(): usize;
    fn countColumns(): usize;
    fn isEmpty(): bool;
    fn getShape(): GridShape;
    fn getRecords(_: auto): &ResizableRecords;
    fn getRecordsMut(_: auto): &mut ResizableRecords;
    fn getConfig(_: auto): &ColoredConfig;
    fn getConfigMut(_: auto): &mut ColoredConfig;
    fn totalWidth(_: auto, alloc: std.mem.Allocator): !usize;
    fn totalHeight(_: auto, alloc: std.mem.Allocator): !usize;
    fn with(_: auto, alloc: std.mem.Allocator, option: TableOption): !&mut Table;
    fn withAll(_: auto, alloc: std.mem.Allocator, options: &[]TableOption): !&mut Table;
    fn withStyle(_: auto, alloc: std.mem.Allocator, s: Style): !&mut Table;
    fn withModify(_: auto, alloc: std.mem.Allocator, m: Modify): !&mut Table;
    fn withAlignment(_: auto, alloc: std.mem.Allocator, a: Alignment): !&mut Table;
    fn withPadding(_: auto, alloc: std.mem.Allocator, p: Padding): !&mut Table;
    fn withMargin(_: auto, alloc: std.mem.Allocator, m: Margin): !&mut Table;
    fn withWidth(_: auto, alloc: std.mem.Allocator, w: Width): !&mut Table;
    fn withHeight(_: auto, alloc: std.mem.Allocator, h: Height): !&mut Table;
    fn withPanel(_: auto, alloc: std.mem.Allocator, p: Panel): !&mut Table;
    fn withShadow(_: auto, alloc: std.mem.Allocator, s: Shadow): !&mut Table;
    fn withHighlight(_: auto, alloc: std.mem.Allocator, h: Highlight): !&mut Table;
    fn withColor(_: auto, alloc: std.mem.Allocator, c: Color): !&mut Table;
    fn withTheme(_: auto, alloc: std.mem.Allocator, t: Theme): !&mut Table;
    fn withColumnNames(_: auto, alloc: std.mem.Allocator, cn: ColumnNames): !&mut Table;
    fn withRowNames(_: auto, alloc: std.mem.Allocator, rn: RowNames): !&mut Table;
    fn fmt(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class CompactTable {
    records: IterRecords,
    cfg: CompactConfig,
    width_override: (&[]usize)?,
    fn fromRows(rows: &[]&[]&[]u8): CompactTable;
    fn fromIterRecords(recs: IterRecords): CompactTable;
    fn withStyle(_: auto, style: Style): &mut CompactTable;
    fn withPadding(_: auto, p: Padding): &mut CompactTable;
    fn withPaddingColor(_: auto, pc: PaddingColor): &mut CompactTable;
    fn withMargin(_: auto, m: Margin): &mut CompactTable;
    fn withMarginColor(_: auto, mc: MarginColor): &mut CompactTable;
    fn withAlignment(_: auto, align_h: AlignmentHorizontal): &mut CompactTable;
    fn withBorderColor(_: auto, bc: BorderColor): &mut CompactTable;
    fn withWidths(_: auto, widths: &[]usize): &mut CompactTable;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn fmt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class IterTable {
    records: IterRecords,
    cfg: SpannedConfig,
    sniff_rows: usize,
    height_override: usize?,
    width_override: usize?,
    fn fromRows(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !IterTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn sniff(_: auto, count: usize): &mut IterTable;
    fn withStyle(_: auto, alloc: std.mem.Allocator, style: Style): !&mut IterTable;
    fn withPadding(_: auto, alloc: std.mem.Allocator, p: Padding): !&mut IterTable;
    fn withHeight(_: auto, h: usize): &mut IterTable;
    fn withWidth(_: auto, w: usize): &mut IterTable;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn fmt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class ExtendedTable {
    fields: std.ArrayList([]u8),
    records: std.ArrayList(std.ArrayList([]u8)),
    template_fn: RecordTemplateFn,
    fn fromRows(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !ExtendedTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn template(_: auto, f: RecordTemplateFn): &mut ExtendedTable;
    fn truncate(_: auto, alloc: std.mem.Allocator, max_width: usize, suffix: &[]u8): !bool;
    fn fmt(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class Builder {
    records: ResizableRecords,
    has_header: bool,
    fn new(): Builder;
    fn fromRows(alloc: std.mem.Allocator, rows: &[]&[]&[]u8): !Builder;
    fn withHeaderAndRows(alloc: std.mem.Allocator, header: &[]&[]u8, rows: &[]&[]&[]u8): !Builder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Builder;
    fn pushRecord(_: auto, alloc: std.mem.Allocator, record: &[]&[]u8): !&mut Builder;
    fn insertRecord(_: auto, alloc: std.mem.Allocator, row_idx: usize, record: &[]&[]u8): !&mut Builder;
    fn removeRecord(_: auto, alloc: std.mem.Allocator, row_idx: usize): &mut Builder;
    fn setHeader(_: auto, alloc: std.mem.Allocator, header: &[]&[]u8): !&mut Builder;
    fn removeHeader(_: auto, alloc: std.mem.Allocator): &mut Builder;
    fn pushColumn(_: auto, alloc: std.mem.Allocator, col: &[]&[]u8): !&mut Builder;
    fn insertColumn(_: auto, alloc: std.mem.Allocator, col_idx: usize, col: &[]&[]u8): !&mut Builder;
    fn removeColumn(_: auto, alloc: std.mem.Allocator, col_idx: usize): &mut Builder;
    fn clear(_: auto, alloc: std.mem.Allocator): &mut Builder;
    fn transpose(_: auto, alloc: std.mem.Allocator): !&mut Builder;
    fn countRecords(): usize;
    fn countColumns(): usize;
    fn isEmpty(): bool;
    fn index(alloc: std.mem.Allocator): !IndexBuilder;
    fn build(alloc: std.mem.Allocator): !Table;
    fn buildInto(_: auto, alloc: std.mem.Allocator): !Table;
    fn buildPool(alloc: std.mem.Allocator): !PoolTable;
    fn buildExtended(alloc: std.mem.Allocator): !ExtendedTable;
}

export class IndexBuilder {
    records: ResizableRecords,
    index_col: usize,
    index_row: usize?,
    index_name: (&[]u8)?,
    hidden: bool,
    transposed: bool,
    has_header: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn column(_: auto, idx: usize): &mut IndexBuilder;
    fn row(_: auto, idx: usize): &mut IndexBuilder;
    fn name(_: auto, title: &[]u8): &mut IndexBuilder;
    fn hide(_: auto): &mut IndexBuilder;
    fn transpose(_: auto): &mut IndexBuilder;
    fn build(_: auto, alloc: std.mem.Allocator): !Table;
}

export class ColumnSpec {
    header: []u8,
    cells: std.ArrayList([]u8),
    align_h: AlignmentHorizontal?,
    color: Color?,
    max_width: usize?,
    fn init(alloc: std.mem.Allocator, header: &[]u8): !ColumnSpec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, val: &[]u8): !void;
}

export class ColumnBuilder {
    columns: std.ArrayList(ColumnSpec),
    style: Style,
    header_color: Color?,
    default_empty: &[]u8,
    fn init(): ColumnBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withStyle(_: auto, s: Style): &mut ColumnBuilder;
    fn withHeaderColor(_: auto, clr: Color): &mut ColumnBuilder;
    fn addColumn(_: auto, alloc: std.mem.Allocator, header: &[]u8, values: &[]&[]u8, align_h: AlignmentHorizontal?, clr: Color?): !&mut ColumnBuilder;
    fn build(alloc: std.mem.Allocator): !Table;
}

export class FluentTableBuilder {
    builder: Builder,
    style: Style,
    padding: Padding,
    margin: Margin,
    align_h: AlignmentHorizontal?,
    header_color: Color?,
    border_color: BorderColor?,
    title: (&[]u8)?,
    footer: (&[]u8)?,
    max_width: usize?,
    shadow: Shadow?,
    fn init(): FluentTableBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn header(_: auto, alloc: std.mem.Allocator, cols: &[]&[]u8): !&mut FluentTableBuilder;
    fn row(_: auto, alloc: std.mem.Allocator, cols: &[]&[]u8): !&mut FluentTableBuilder;
    fn setStyle(_: auto, s: Style): &mut FluentTableBuilder;
    fn setPadding(_: auto, p: Padding): &mut FluentTableBuilder;
    fn setMargin(_: auto, m: Margin): &mut FluentTableBuilder;
    fn setAlignment(_: auto, a: AlignmentHorizontal): &mut FluentTableBuilder;
    fn setHeaderColor(_: auto, c: Color): &mut FluentTableBuilder;
    fn setBorderColor(_: auto, bc: BorderColor): &mut FluentTableBuilder;
    fn setTitle(_: auto, t: &[]u8): &mut FluentTableBuilder;
    fn setFooter(_: auto, f: &[]u8): &mut FluentTableBuilder;
    fn setMaxWidth(_: auto, w: usize): &mut FluentTableBuilder;
    fn setShadow(_: auto, sh: Shadow): &mut FluentTableBuilder;
    fn build(alloc: std.mem.Allocator): !Table;
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export class RecordsView {
    source: &ResizableRecords,
    row_offset: usize,
    col_offset: usize,
    row_limit: usize,
    col_limit: usize,
    fn full(src: &ResizableRecords): RecordsView;
    fn window(src: &ResizableRecords, row_off: usize, col_off: usize, rows: usize, cols: usize): RecordsView;
    fn countRows(): usize;
    fn countColumns(): usize;
    fn getText(pos: Position): &[]u8;
    fn toTable(alloc: std.mem.Allocator): !Table;
}

export class Settings {
    options: std.ArrayList(TableOption),
    fn empty(): Settings;
    fn fromSlice(alloc: std.mem.Allocator, opts: &[]TableOption): !Settings;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn with(_: auto, alloc: std.mem.Allocator, opt: TableOption): !&mut Settings;
    fn extend(_: auto, alloc: std.mem.Allocator, other: &Settings): !&mut Settings;
    fn withStyle(_: auto, alloc: std.mem.Allocator, s: Style): !&mut Settings;
    fn withAlignment(_: auto, alloc: std.mem.Allocator, a: Alignment): !&mut Settings;
    fn withPadding(_: auto, alloc: std.mem.Allocator, p: Padding): !&mut Settings;
    fn withMargin(_: auto, alloc: std.mem.Allocator, m: Margin): !&mut Settings;
    fn withColor(_: auto, alloc: std.mem.Allocator, c: Color): !&mut Settings;
    fn withBorderColor(_: auto, alloc: std.mem.Allocator, bc: BorderColor): !&mut Settings;
    fn withColorization(_: auto, alloc: std.mem.Allocator, cz: Colorization): !&mut Settings;
    fn withWidth(_: auto, alloc: std.mem.Allocator, w: Width): !&mut Settings;
    fn withHeight(_: auto, alloc: std.mem.Allocator, h: Height): !&mut Settings;
    fn withModify(_: auto, alloc: std.mem.Allocator, m: Modify): !&mut Settings;
    fn withPanel(_: auto, alloc: std.mem.Allocator, p: Panel): !&mut Settings;
    fn withShadow(_: auto, alloc: std.mem.Allocator, sh: Shadow): !&mut Settings;
    fn withHighlight(_: auto, alloc: std.mem.Allocator, hi: Highlight): !&mut Settings;
    fn withTheme(_: auto, alloc: std.mem.Allocator, th: Theme): !&mut Settings;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export class Selectors {
    fn dataRows(): Object;
    fn headerRow(): Object;
    fn footerRow(): Object;
    fn evenRows(): Object;
    fn oddRows(): Object;
    fn evenColumns(): Object;
    fn oddColumns(): Object;
    fn columnBody(col: usize): Object;
    fn bodyWithoutHeaderAndFirstCol(): Object;
}

export enum CellQueryKind {
    StartsWith,
    EndsWith,
    ContainsIgnoreCase,
    LengthGreaterThan,
    LengthLessThan,
    NumericGreaterThan,
    NumericLessThan,
    NumericBetween,
    MatchesGlob
}

export class CellQuery {
    kind: CellQueryKind,
    pattern: &[]u8,
    num_a: f64,
    num_b: f64,
    len_bound: usize,
    fn startsWith(prefix: &[]u8): CellQuery;
    fn endsWith(suffix: &[]u8): CellQuery;
    fn containsIgnoreCase(needle: &[]u8): CellQuery;
    fn lengthGt(n: usize): CellQuery;
    fn lengthLt(n: usize): CellQuery;
    fn numericGt(threshold: f64): CellQuery;
    fn numericLt(threshold: f64): CellQuery;
    fn numericBetween(lo: f64, hi: f64): CellQuery;
    fn glob(pattern: &[]u8): CellQuery;
    fn matches(text: &[]u8): bool;
    fn collectPositions(alloc: std.mem.Allocator, records: &VecRecords): !std.ArrayList(Position);
    fn modifyTable(alloc: std.mem.Allocator, table: &mut Table, option: CellOption): !usize;
}

export fn parseLooseFloat(text: &[]u8): f64?;
export fn containsAsciiIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn globMatch(pattern: &[]u8, text: &[]u8): bool;
export class TabledSchema {
    headers: &[]&[]u8,
    fn init(headers: &[]&[]u8): TabledSchema;
    fn length(): usize;
    fn toBuilder(alloc: std.mem.Allocator): !Builder;
}

export class TabledRow {
    fields: std.ArrayList([]u8),
    fn init(): TabledRow;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushStr(_: auto, alloc: std.mem.Allocator, val: &[]u8): !void;
    fn pushInt(_: auto, alloc: std.mem.Allocator, val: i64): !void;
    fn pushUint(_: auto, alloc: std.mem.Allocator, val: u64): !void;
    fn pushFloat(_: auto, alloc: std.mem.Allocator, val: f64): !void;
    fn pushBool(_: auto, alloc: std.mem.Allocator, val: bool): !void;
    fn pushOptionStr(_: auto, alloc: std.mem.Allocator, val: (&[]u8)?, default_str: &[]u8): !void;
    fn pushToBuilder(alloc: std.mem.Allocator, builder: &mut Builder): !void;
}

export fn displayOption(opt: (&[]u8)?, default_str: &[]u8): &[]u8;
export fn displayOptionEmpty(opt: (&[]u8)?): &[]u8;
export fn displayBool(v: bool): &[]u8;
export fn displayInt(alloc: std.mem.Allocator, v: i64): ![]u8;
export fn displayUint(alloc: std.mem.Allocator, v: u64): ![]u8;
export fn displayFloat(alloc: std.mem.Allocator, v: f64): ![]u8;
export fn displaySlice(alloc: std.mem.Allocator, items: &[]&[]u8, sep: &[]u8): ![]u8;
export class MapEntry {
    key: &[]u8,
    value: &[]u8,
}

export fn displayMap(alloc: std.mem.Allocator, entries: &[]MapEntry, kv_sep: &[]u8, entry_sep: &[]u8): ![]u8;
export class Row {
    fn combine(alloc: std.mem.Allocator, tables: &[]&Table): !Table;
    fn fromCells(alloc: std.mem.Allocator, cells: &[]&[]u8): !Table;
}

export class Col {
    fn combine(alloc: std.mem.Allocator, tables: &[]&Table): !Table;
    fn fromCells(alloc: std.mem.Allocator, cells: &[]&[]u8): !Table;
}

export fn assertTableWidth(rendered: &[]u8, expected_width: usize): !void;
export fn assertTableHeight(rendered: &[]u8, expected_height: usize): !void;
export fn assertTableUniformWidth(rendered: &[]u8): !void;
export fn assertTableEq(actual: &[]u8, expected: &[]u8): !void;
export fn displayBytes(alloc: std.mem.Allocator, bytes: u64): ![]u8;
export fn displayDurationMs(alloc: std.mem.Allocator, ms: u64): ![]u8;
export fn displayPercent(alloc: std.mem.Allocator, ratio: f64): ![]u8;
export fn displayCurrency(alloc: std.mem.Allocator, symbol: &[]u8, amount: f64): ![]u8;
export fn displayHex(alloc: std.mem.Allocator, value: u64): ![]u8;
export fn displayBinary(alloc: std.mem.Allocator, value: u64): ![]u8;
export fn displayBullets(alloc: std.mem.Allocator, items: &[]&[]u8, bullet: &[]u8): ![]u8;
export fn displayTruncated(alloc: std.mem.Allocator, text: &[]u8, max_w: usize, suffix: &[]u8): ![]u8;
export fn displayWrapped(alloc: std.mem.Allocator, text: &[]u8, max_w: usize): ![]u8;
export fn displayQuoted(alloc: std.mem.Allocator, text: &[]u8): ![]u8;
export class TableAssert {
    fn width(rendered: &[]u8, expected_w: usize): !void;
    fn height(rendered: &[]u8, expected_h: usize): !void;
    fn uniformWidth(rendered: &[]u8): !void;
    fn contains(rendered: &[]u8, needle: &[]u8): !void;
    fn notContains(rendered: &[]u8, needle: &[]u8): !void;
    fn strippedEq(alloc: std.mem.Allocator, actual: &[]u8, expected: &[]u8): !void;
    fn shape(table: &Table, rows: usize, cols: usize): !void;
}

export class GridComposer {
    fn horizontal(alloc: std.mem.Allocator, blocks: &[]&[]u8, gap: usize): ![]u8;
    fn vertical(alloc: std.mem.Allocator, blocks: &[]&[]u8, gap: usize, align_h: AlignmentHorizontal): ![]u8;
}

export enum SortOrder {
    Ascending,
    Descending
}

export enum SortMode {
    Lexicographic,
    CaseInsensitive,
    Numeric
}

export class TableSort {
    column: usize,
    order: SortOrder,
    mode: SortMode,
    keep_header: bool,
    fn byColumn(col: usize, order: SortOrder): TableSort;
    fn byColumnNumeric(col: usize, order: SortOrder): TableSort;
    fn byColumnIgnoreCase(col: usize, order: SortOrder): TableSort;
    fn includeHeader(): TableSort;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export class TableFilter {
    fn keepRowsMatching(alloc: std.mem.Allocator, table: &mut Table, col: usize, query: CellQuery, keep_header: bool): !usize;
    fn dropEmptyRows(alloc: std.mem.Allocator, table: &mut Table): usize;
    fn dropEmptyColumns(alloc: std.mem.Allocator, table: &mut Table): usize;
}

export enum AggregateOp {
    None,
    Label,
    Count,
    Sum,
    Avg,
    Min,
    Max
}

export class ColumnStats {
    count: usize,
    sum: f64,
    min: f64,
    max: f64,
    fn avg(): f64;
    fn compute(records: &ResizableRecords, col: usize, start_row: usize): ColumnStats;
}

export class SummaryRow {
    fn appendTotals(alloc: std.mem.Allocator, table: &mut Table, label: &[]u8, ops: &[]AggregateOp, skip_header: bool): !void;
}

export class TableExport {
    fn toCsv(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn toTsv(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn fromCsv(alloc: std.mem.Allocator, csv_text: &[]u8): !Table;
    fn fromTsv(alloc: std.mem.Allocator, tsv_text: &[]u8): !Table;
    fn toHtml(alloc: std.mem.Allocator, table: &Table, has_header: bool): ![]u8;
    fn toJson(alloc: std.mem.Allocator, table: &Table, use_header_keys: bool): ![]u8;
}

export class CellDiff {
    pos: Position,
    left: &[]u8,
    right: &[]u8,
}

export class TableDiff {
    fn diffPositions(alloc: std.mem.Allocator, lhs: &Table, rhs: &Table): !std.ArrayList(CellDiff);
    fn buildDiffTable(alloc: std.mem.Allocator, lhs: &Table, rhs: &Table): !Table;
}

export class MarkdownTable {
    alignments: std.ArrayList(AlignmentHorizontal),
    escape_pipes: bool,
    compact: bool,
    fn init(): MarkdownTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setAlignments(_: auto, alloc: std.mem.Allocator, aligns: &[]AlignmentHorizontal): !&mut MarkdownTable;
    fn setCompact(_: auto, on: bool): &mut MarkdownTable;
    fn setEscapePipes(_: auto, on: bool): &mut MarkdownTable;
    fn render(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn parse(alloc: std.mem.Allocator, md_text: &[]u8): !Table;
}

export class LatexTabular {
    booktabs: bool,
    caption: (&[]u8)?,
    label: (&[]u8)?,
    fn init(): LatexTabular;
    fn withBooktabs(on: bool): LatexTabular;
    fn withCaption(cap: &[]u8): LatexTabular;
    fn withLabel(lbl: &[]u8): LatexTabular;
    fn render(alloc: std.mem.Allocator, table: &Table): ![]u8;
}

export class MarkupExporters {
    fn toOrgMode(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn toAsciiDoc(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn toMediaWiki(alloc: std.mem.Allocator, table: &Table): ![]u8;
}

export class TreeRowNode {
    depth: usize,
    label: []u8,
    extra_cols: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, depth: usize, label: &[]u8, cols: &[]&[]u8): !TreeRowNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TreeGlyphs {
    branch: &[]u8,
    last_branch: &[]u8,
    vertical: &[]u8,
    blank: &[]u8,
    fn unicode(): TreeGlyphs;
    fn ascii(): TreeGlyphs;
}

export class TreeTable {
    headers: std.ArrayList([]u8),
    nodes: std.ArrayList(TreeRowNode),
    glyphs: TreeGlyphs,
    fn init(): TreeTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setHeaders(_: auto, alloc: std.mem.Allocator, hdrs: &[]&[]u8): !&mut TreeTable;
    fn setGlyphs(_: auto, g: TreeGlyphs): &mut TreeTable;
    fn pushNode(_: auto, alloc: std.mem.Allocator, depth: usize, label: &[]u8, cols: &[]&[]u8): !&mut TreeTable;
    fn hasNextSiblingAt(idx: usize, target_depth: usize): bool;
    fn build(alloc: std.mem.Allocator): !Table;
}

export enum PivotAgg {
    Sum,
    Count,
    Avg,
    Min,
    Max,
    First,
    Last
}

export class PivotTable {
    row_keys: std.ArrayList([]u8),
    col_keys: std.ArrayList([]u8),
    cells: std.AutoHashMapUnmanaged(Position, PivotCellAccum),
    agg: PivotAgg,
    corner_label: &[]u8,
    include_totals: bool,
    empty_fill: &[]u8,
    fn init(agg: PivotAgg): PivotTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCornerLabel(_: auto, label: &[]u8): &mut PivotTable;
    fn setIncludeTotals(_: auto, on: bool): &mut PivotTable;
    fn setEmptyFill(_: auto, fill: &[]u8): &mut PivotTable;
    fn findOrInsertKey(alloc: std.mem.Allocator, list: &mut std.ArrayList([]u8), key: &[]u8): !usize;
    fn add(_: auto, alloc: std.mem.Allocator, row_key: &[]u8, col_key: &[]u8, value: f64): !void;
    fn build(alloc: std.mem.Allocator): !Table;
}

export class GroupByTable {
    fn groupByColumn(alloc: std.mem.Allocator, src: &Table, key_col: usize, has_header: bool): !Table;
}

export class BarChartCell {
    width: usize,
    show_percent: bool,
    fill_char: u21,
    empty_char: u21,
    color: Color?,
    fn init(width: usize): BarChartCell;
    fn withPercent(on: bool): BarChartCell;
    fn withColor(clr: Color): BarChartCell;
    fn withEmptyChar(c: u21): BarChartCell;
    fn format(alloc: std.mem.Allocator, ratio_in: f64): ![]u8;
}

export class SparklineCell {
    color: Color?,
    min_override: f64?,
    max_override: f64?,
    fn init(): SparklineCell;
    fn withColor(clr: Color): SparklineCell;
    fn withRange(lo: f64, hi: f64): SparklineCell;
    fn format(alloc: std.mem.Allocator, samples: &[]f64): ![]u8;
}

export enum ProgressBarStyle {
    Ascii,
    Modern,
    Block
}

export class ProgressBarCell {
    width: usize,
    style: ProgressBarStyle,
    show_percent: bool,
    fn init(width: usize, style: ProgressBarStyle): ProgressBarCell;
    fn format(alloc: std.mem.Allocator, ratio_in: f64): ![]u8;
}

export enum BadgeKind {
    Ok,
    Warn,
    Error,
    Info,
    Skip
}

export class HeatmapColorizer {
    low: Rgb,
    mid: Rgb?,
    high: Rgb,
    skip_header: bool,
    fn greenYellowRed(): HeatmapColorizer;
    fn blueToRed(): HeatmapColorizer;
    fn applyColumn(alloc: std.mem.Allocator, table: &mut Table, col: usize): !void;
}

export class PagedTable {
    source: &Table,
    rows_per_page: usize,
    repeat_header: bool,
    show_page_footer: bool,
    style: Style,
    fn init(source: &Table, rows_per_page: usize): PagedTable;
    fn withStyle(s: Style): PagedTable;
    fn withRepeatHeader(on: bool): PagedTable;
    fn withPageFooter(on: bool): PagedTable;
    fn pageCount(): usize;
    fn buildPage(alloc: std.mem.Allocator, page_index: usize): !Table;
    fn renderPage(alloc: std.mem.Allocator, page_index: usize): ![]u8;
}

export class StreamingTableWriter {
    col_widths: std.ArrayList(usize),
    borders: BordersChar,
    pad_left: usize,
    pad_right: usize,
    started: bool,
    rows_written: usize,
    fn init(alloc: std.mem.Allocator, widths: &[]usize, style: Style): !StreamingTableWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeTopBorder(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn writeSeparator(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn writeRow(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), cells: &[]&[]u8): !void;
    fn finish(_: auto, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn writeHLine(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), main: u21?, left: u21?, right: u21?, inter: u21?): !void;
}

export class FixedWidthTable {
    max_width: usize,
    prefer_wrap: bool,
    keep_words: bool,
    truncate_suffix: &[]u8,
    priority: Peaker,
    fn init(max_width: usize): FixedWidthTable;
    fn preferTruncate(suffix: &[]u8): FixedWidthTable;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export class TableSnapshot {
    rendered: []u8,
    count_rows: usize,
    count_cols: usize,
    width: usize,
    height: usize,
    fn capture(alloc: std.mem.Allocator, table: &mut Table): !TableSnapshot;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn eql(other: TableSnapshot): bool;
}

export enum KvEntryKind {
    Pair,
    Section,
    Blank
}

export class KvEntry {
    kind: KvEntryKind,
    key: []u8,
    value: []u8,
    indent: usize,
    value_color: Color?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class KeyValueTable {
    entries: std.ArrayList(KvEntry),
    separator: &[]u8,
    key_color: Color?,
    section_color: Color?,
    align_keys_right: bool,
    indent_width: usize,
    frame_style: Style?,
    title: (&[]u8)?,
    fn init(): KeyValueTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withSeparator(_: auto, sep: &[]u8): &mut KeyValueTable;
    fn withKeyColor(_: auto, clr: Color): &mut KeyValueTable;
    fn withSectionColor(_: auto, clr: Color): &mut KeyValueTable;
    fn alignKeysRight(_: auto, on: bool): &mut KeyValueTable;
    fn withFrame(_: auto, s: Style): &mut KeyValueTable;
    fn withTitle(_: auto, t: &[]u8): &mut KeyValueTable;
    fn add(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !&mut KeyValueTable;
    fn addIndented(_: auto, alloc: std.mem.Allocator, indent: usize, key: &[]u8, value: &[]u8): !&mut KeyValueTable;
    fn addColored(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8, clr: Color): !&mut KeyValueTable;
    fn addSection(_: auto, alloc: std.mem.Allocator, name: &[]u8): !&mut KeyValueTable;
    fn addBlank(_: auto, alloc: std.mem.Allocator): !&mut KeyValueTable;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toTable(alloc: std.mem.Allocator, style: Style): !Table;
}

export enum MatrixBracket {
    Square,
    Paren,
    Pipe,
    DoublePipe,
    Curly,
    Boxed
}

export class MatrixTable {
    rows: usize,
    cols: usize,
    data: std.ArrayList(f64),
    bracket: MatrixBracket,
    precision: usize,
    row_labels: std.ArrayList([]u8),
    col_labels: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, rows: usize, cols: usize, values: &[]f64): !MatrixTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withBracket(_: auto, b: MatrixBracket): &mut MatrixTable;
    fn withPrecision(_: auto, p: usize): &mut MatrixTable;
    fn setLabels(_: auto, alloc: std.mem.Allocator, r_labels: &[]&[]u8, c_labels: &[]&[]u8): !&mut MatrixTable;
    fn get(r: usize, c: usize): f64;
    fn set(_: auto, r: usize, c: usize, val: f64);
    fn formatElem(alloc: std.mem.Allocator, val: f64): ![]u8;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn toTable(alloc: std.mem.Allocator): !Table;
}

export class CalendarTable {
    year: i32,
    month: u8,
    highlight_day: u8?,
    monday_first: bool,
    style: Style,
    fn init(year: i32, month: u8): CalendarTable;
    fn highlightDay(day: u8): CalendarTable;
    fn sundayFirst(): CalendarTable;
    fn withStyle(s: Style): CalendarTable;
    fn isLeapYear(y: i32): bool;
    fn daysInMonth(y: i32, m: u8): u8;
    fn dayOfWeek(y_in: i32, m: u8, d: u8): u8;
    fn build(alloc: std.mem.Allocator): !Table;
}

export enum JoinKind {
    Inner,
    Left,
    Right,
    FullOuter
}

export class TableJoin {
    kind: JoinKind,
    lhs_key_col: usize,
    rhs_key_col: usize,
    has_header: bool,
    missing_fill: &[]u8,
    fn inner(lhs_col: usize, rhs_col: usize): TableJoin;
    fn left(lhs_col: usize, rhs_col: usize): TableJoin;
    fn right(lhs_col: usize, rhs_col: usize): TableJoin;
    fn fullOuter(lhs_col: usize, rhs_col: usize): TableJoin;
    fn withMissingFill(fill: &[]u8): TableJoin;
    fn execute(alloc: std.mem.Allocator, lhs: &Table, rhs: &Table): !Table;
}

export class TableDeduplicate {
    fn byColumn(alloc: std.mem.Allocator, table: &mut Table, col: usize, keep_header: bool): !usize;
    fn fullRows(alloc: std.mem.Allocator, table: &mut Table, keep_header: bool): !usize;
}

export class TableNormalize {
    fn trimAllCells(alloc: std.mem.Allocator, table: &mut Table): !void;
    fn fillEmpty(alloc: std.mem.Allocator, table: &mut Table, fill: &[]u8): !usize;
    fn renameHeader(alloc: std.mem.Allocator, table: &mut Table, old_name: &[]u8, new_name: &[]u8): !bool;
    fn selectColumns(alloc: std.mem.Allocator, src: &Table, col_indices: &[]usize): !Table;
    fn selectColumnsByName(alloc: std.mem.Allocator, src: &Table, names: &[]&[]u8): !Table;
}

export class TableWindow {
    fn head(alloc: std.mem.Allocator, src: &Table, n: usize, keep_header: bool): !Table;
    fn tail(alloc: std.mem.Allocator, src: &Table, n: usize, keep_header: bool): !Table;
    fn sliceRows(alloc: std.mem.Allocator, src: &Table, lo_in: usize, hi_in: usize, prepend_header: bool): !Table;
    fn sampleEvery(alloc: std.mem.Allocator, src: &Table, step_in: usize, keep_header: bool): !Table;
}

export enum DetectedTableFormat {
    AsciiBox,
    UnicodeBox,
    Markdown,
    Psql,
    Csv,
    Tsv,
    Unknown
}

export class TableParser {
    fn detectFormat(text: &[]u8): DetectedTableFormat;
    fn parseAscii(alloc: std.mem.Allocator, text: &[]u8): !Table;
    fn parseUnicodeBox(alloc: std.mem.Allocator, text: &[]u8): !Table;
}

export class AnsiInspection {
    total_sequences: usize,
    reset_sequences: usize,
    unclosed_lines: usize,
    has_osc8_links: bool,
    fn isBalanced(): bool;
    fn inspect(rendered: &[]u8): AnsiInspection;
}

export enum InferredColumnType {
    Empty,
    Boolean,
    Integer,
    Float,
    Currency,
    Percent,
    IsoDate,
    String
}

export class ColumnSchemaInference {
    fn classifyCell(raw: &[]u8): InferredColumnType;
    fn inferColumn(table: &Table, col: usize, has_header: bool): InferredColumnType;
    fn autoAlignTable(alloc: std.mem.Allocator, table: &mut Table, has_header: bool): !void;
}

export class StyleMetadata {
    preset: StylePreset,
    name: &[]u8,
    ascii_only: bool,
    has_outer_frame: bool,
    has_inner_horizontals: bool,
    has_inner_verticals: bool,
    header_rule_only: bool,
}

export class StyleCatalog {
    fn metadata(preset: StylePreset): StyleMetadata;
    fn buildCatalogTable(alloc: std.mem.Allocator): !Table;
}

export class TableMetrics {
    count_rows: usize,
    count_cols: usize,
    total_cells: usize,
    non_empty_cells: usize,
    multiline_cells: usize,
    max_cell_width: usize,
    max_cell_lines: usize,
    total_text_bytes: usize,
    fn analyze(table: &Table): TableMetrics;
    fn density(): f64;
    fn toReportTable(alloc: std.mem.Allocator): !Table;
}

export class TableProfile {
    style_preset: StylePreset,
    pad_left: usize,
    pad_right: usize,
    pad_top: usize,
    pad_bottom: usize,
    margin_left: usize,
    margin_right: usize,
    margin_top: usize,
    margin_bottom: usize,
    align_h: AlignmentHorizontal,
    fn default(): TableProfile;
    fn serialize(alloc: std.mem.Allocator): ![]u8;
    fn parse(text: &[]u8): TableProfile;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export enum CalloutKind {
    Note,
    Tip,
    Info,
    Warning,
    Error,
    Success
}

export class CalloutBox {
    title: &[]u8,
    body: &[]u8,
    max_width: usize,
    pad_h: usize,
    style: Style,
    border_color: Color?,
    title_color: Color?,
    fn new(title: &[]u8, body: &[]u8): CalloutBox;
    fn fromKind(kind: CalloutKind, body: &[]u8): CalloutBox;
    fn withMaxWidth(w: usize): CalloutBox;
    fn withStyle(s: Style): CalloutBox;
    fn withBorderColor(clr: Color): CalloutBox;
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export class SplitPaneView {
    divider: u21,
    gap: usize,
    divider_color: Color?,
    fn init(): SplitPaneView;
    fn withDivider(c: u21): SplitPaneView;
    fn withGap(g: usize): SplitPaneView;
    fn withDividerColor(clr: Color): SplitPaneView;
    fn render(alloc: std.mem.Allocator, left_block: &[]u8, right_block: &[]u8): ![]u8;
}

export class DashboardLayout {
    rows: std.ArrayList(std.ArrayList([]u8)),
    title: (&[]u8)?,
    footer: (&[]u8)?,
    col_gap: usize,
    row_gap: usize,
    fn init(): DashboardLayout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setTitle(_: auto, t: &[]u8): &mut DashboardLayout;
    fn setFooter(_: auto, f: &[]u8): &mut DashboardLayout;
    fn setGaps(_: auto, col_gap: usize, row_gap: usize): &mut DashboardLayout;
    fn addSingleRow(_: auto, alloc: std.mem.Allocator, block: &[]u8): !&mut DashboardLayout;
    fn addMultiRow(_: auto, alloc: std.mem.Allocator, blocks: &[]&[]u8): !&mut DashboardLayout;
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export class ComputedColumn {
    fn addRowNumber(alloc: std.mem.Allocator, table: &mut Table, title: &[]u8, has_header: bool): !void;
    fn addPercentOfTotal(alloc: std.mem.Allocator, table: &mut Table, source_col: usize, header_name: &[]u8, has_header: bool): !void;
    fn addRunningTotal(alloc: std.mem.Allocator, table: &mut Table, source_col: usize, header_name: &[]u8, has_header: bool): !void;
    fn addDeltaColumn(alloc: std.mem.Allocator, table: &mut Table, col_a: usize, col_b: usize, header_name: &[]u8, has_header: bool, colorize: bool): !void;
    fn addBarColumn(alloc: std.mem.Allocator, table: &mut Table, source_col: usize, header_name: &[]u8, bar_width: usize, has_header: bool): !void;
}

export class NumericFormatter {
    fn formatGroupedInt(alloc: std.mem.Allocator, val: i64, sep: u8): ![]u8;
    fn formatSi(alloc: std.mem.Allocator, val: f64): ![]u8;
    fn applySiToColumn(alloc: std.mem.Allocator, table: &mut Table, col: usize, has_header: bool): !void;
}

export class CanvasCell {
    ch: u21,
    color: Color?,
    is_continuation: bool,
    fn blank(): CanvasCell;
}

export class BorderCanvas {
    width: usize,
    height: usize,
    cells: std.ArrayList(CanvasCell),
    fn init(alloc: std.mem.Allocator, width: usize, height: usize): !BorderCanvas;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn inBounds(x: usize, y: usize): bool;
    fn get(x: usize, y: usize): CanvasCell;
    fn put(_: auto, x: usize, y: usize, ch: u21, clr: Color?);
    fn fillRect(_: auto, x: usize, y: usize, w: usize, h: usize, ch: u21, clr: Color?);
    fn drawHLine(_: auto, x: usize, y: usize, len: usize, family: BoxFamily, clr: Color?);
    fn drawVLine(_: auto, x: usize, y: usize, len: usize, family: BoxFamily, clr: Color?);
    fn drawBox(_: auto, x: usize, y: usize, w: usize, h: usize, family: BoxFamily, clr: Color?);
    fn drawText(_: auto, x: usize, y: usize, text: &[]u8, max_w: usize, clr: Color?);
    fn drawAlignedText(_: auto, x: usize, y: usize, span_w: usize, text: &[]u8, align_h: AlignmentHorizontal, clr: Color?);
    fn blitBlock(_: auto, dst_x: usize, dst_y: usize, block: &[]u8, clr: Color?);
    fn blitCanvas(_: auto, dst_x: usize, dst_y: usize, src: &BorderCanvas, transparent_spaces: bool);
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export fn glyphConnectivityMask(ch: u21): u4;
export fn mergeBoxGlyph(existing: u21, family: BoxFamily, up: bool, right: bool, down: bool, left: bool): u21;
export class BenchmarkEntry {
    name: &[]u8,
    ops_per_sec: f64,
    mean_us: f64,
    p99_us: f64,
}

export class BenchmarkReport {
    entries: std.ArrayList(BenchmarkEntry),
    style: Style,
    bar_width: usize,
    fn init(): BenchmarkReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, entry: BenchmarkEntry): !&mut BenchmarkReport;
    fn withStyle(_: auto, s: Style): &mut BenchmarkReport;
    fn build(alloc: std.mem.Allocator): !Table;
}

export class TestSuiteResult {
    suite: &[]u8,
    passed: usize,
    failed: usize,
    skipped: usize,
    duration_ms: u64,
}

export class TestSummaryReport {
    suites: std.ArrayList(TestSuiteResult),
    style: Style,
    fn init(): TestSummaryReport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, res: TestSuiteResult): !&mut TestSummaryReport;
    fn withStyle(_: auto, s: Style): &mut TestSummaryReport;
    fn build(alloc: std.mem.Allocator): !Table;
}

export class HistogramTable {
    num_bins: usize,
    bar_width: usize,
    style: Style,
    fn init(num_bins: usize): HistogramTable;
    fn withBarWidth(w: usize): HistogramTable;
    fn withStyle(s: Style): HistogramTable;
    fn build(alloc: std.mem.Allocator, samples: &[]f64): !Table;
}

export class TableViewport {
    source: &Table,
    scroll_row: usize,
    scroll_col: usize,
    visible_rows: usize,
    visible_cols: usize,
    freeze_header: bool,
    freeze_first_col: bool,
    cursor_row: usize?,
    cursor_col: usize?,
    cursor_color: Color,
    style: Style,
    fn init(source: &Table, visible_rows: usize, visible_cols: usize): TableViewport;
    fn withFreeze(_: auto, header: bool, first_col: bool): &mut TableViewport;
    fn withStyle(_: auto, s: Style): &mut TableViewport;
    fn setCursor(_: auto, row: usize, col: usize): &mut TableViewport;
    fn scrollDown(_: auto, delta: usize);
    fn scrollUp(_: auto, delta: usize);
    fn scrollRight(_: auto, delta: usize);
    fn scrollLeft(_: auto, delta: usize);
    fn maxScrollRow(): usize;
    fn maxScrollCol(): usize;
    fn buildSlice(alloc: std.mem.Allocator): !Table;
    fn render(alloc: std.mem.Allocator): ![]u8;
}

export enum SearchMode {
    Exact,
    Contains,
    ContainsIgnoreCase,
    Glob
}

export class TableSearch {
    matches: std.ArrayList(Position),
    current: usize,
    fn init(): TableSearch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn search(_: auto, alloc: std.mem.Allocator, table: &Table, needle: &[]u8, mode: SearchMode, skip_header: bool): !usize;
    fn count(): usize;
    fn currentMatch(): Position?;
    fn nextMatch(_: auto): Position?;
    fn prevMatch(_: auto): Position?;
    fn highlightMatches(alloc: std.mem.Allocator, table: &mut Table, match_color: Color, active_color: Color): !void;
}

export enum ValidationRuleKind {
    NotEmpty,
    IsInteger,
    IsFloat,
    MinLength,
    MaxLength,
    NumericMin,
    NumericMax,
    MatchesGlob,
    Unique
}

export class ValidationRule {
    col: usize,
    kind: ValidationRuleKind,
    len_bound: usize,
    num_bound: f64,
    pattern: &[]u8,
    fn notEmpty(col: usize): ValidationRule;
    fn isInteger(col: usize): ValidationRule;
    fn isFloat(col: usize): ValidationRule;
    fn minLength(col: usize, n: usize): ValidationRule;
    fn maxLength(col: usize, n: usize): ValidationRule;
    fn numericMin(col: usize, lo: f64): ValidationRule;
    fn numericMax(col: usize, hi: f64): ValidationRule;
    fn matchesGlob(col: usize, pat: &[]u8): ValidationRule;
    fn unique(col: usize): ValidationRule;
}

export class ValidationViolation {
    pos: Position,
    rule_kind: ValidationRuleKind,
    message: &[]u8,
}

export class TableValidator {
    rules: std.ArrayList(ValidationRule),
    skip_header: bool,
    fn init(): TableValidator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRule(_: auto, alloc: std.mem.Allocator, rule: ValidationRule): !&mut TableValidator;
    fn includeHeader(_: auto): &mut TableValidator;
    fn validate(alloc: std.mem.Allocator, table: &Table): !std.ArrayList(ValidationViolation);
    fn highlightViolations(alloc: std.mem.Allocator, table: &mut Table, violations: &[]ValidationViolation, error_color: Color): !void;
}

export class CellSanitizer {
    strip_ansi: bool,
    clean_control: bool,
    collapse_spaces: bool,
    single_line: bool,
    fn init(): CellSanitizer;
    fn withStripAnsi(on: bool): CellSanitizer;
    fn withCollapseSpaces(on: bool): CellSanitizer;
    fn withSingleLine(on: bool): CellSanitizer;
    fn sanitizeText(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !void;
}

export class CellPatch {
    pos: Position,
    old_value: []u8,
    new_value: []u8,
    fn init(alloc: std.mem.Allocator, pos: Position, old_v: &[]u8, new_v: &[]u8): !CellPatch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TablePatch {
    edits: std.ArrayList(CellPatch),
    fn init(): TablePatch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEmpty(): bool;
    fn count(): usize;
    fn compute(alloc: std.mem.Allocator, base: &Table, target: &Table): !TablePatch;
    fn apply(alloc: std.mem.Allocator, table: &mut Table): !usize;
    fn revert(alloc: std.mem.Allocator, table: &mut Table): !usize;
    fn toAuditTable(alloc: std.mem.Allocator): !Table;
}

export enum ConflictStrategy {
    PreferOurs,
    PreferTheirs,
    MarkConflict
}

export class Merge3Result {
    merged: Table,
    conflicts: std.ArrayList(Position),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasConflicts(): bool;
}

export class TableMerge3 {
    fn merge(alloc: std.mem.Allocator, base: &Table, ours: &Table, theirs: &Table, strategy: ConflictStrategy): !Merge3Result;
}

export class FixedWidthParser {
    col_starts: &[]usize,
    trim_cells: bool,
    fn init(col_starts: &[]usize): FixedWidthParser;
    fn withTrim(on: bool): FixedWidthParser;
    fn inferColumnStarts(alloc: std.mem.Allocator, header_line: &[]u8): !std.ArrayList(usize);
    fn parse(alloc: std.mem.Allocator, input: &[]u8): !Table;
}

export class SqlExporter {
    table_name: &[]u8,
    quote_identifiers: bool,
    fn init(table_name: &[]u8): SqlExporter;
    fn withQuoteIdentifiers(on: bool): SqlExporter;
    fn toCreateTable(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn toInserts(alloc: std.mem.Allocator, table: &Table): ![]u8;
}

export class StructuredExporters {
    fn toYaml(alloc: std.mem.Allocator, table: &Table): ![]u8;
    fn toToml(alloc: std.mem.Allocator, table: &Table, array_name: &[]u8): ![]u8;
}

