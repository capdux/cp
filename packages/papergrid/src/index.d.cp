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

export fn scanAnsiSequence(data: &[]u8, start: usize): usize;
export fn parseAnsiColorSlices(s: &[]u8): ANSIStr?;
export fn hasAnsi(s: &[]u8): bool;
export fn stripAnsi(src: &[]u8, out: []u8): (&[]u8)?;
export fn containsAnsi(s: &[]u8): bool;
export fn stripAnsiAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class ActiveColor {
    current: ANSIStr?,
    fn init(): ActiveColor;
}

export fn prepareAnsiColoring(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), next_color: ANSIStr?, used_color: &mut ActiveColor): !void;
export fn finishAnsiColoring(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), used_color: &mut ActiveColor): !void;
export class TextDimension {
    count_lines: usize,
    max_width: usize,
    fn init(count_lines: usize, max_width: usize): TextDimension;
    fn eql(other: TextDimension): bool;
}

export fn getCharWidth(c: u21): usize;
export fn getStringWidth(text: &[]u8): usize;
export fn getLineWidth(text: &[]u8): usize;
export fn getTextWidth(text: &[]u8): usize;
export fn getTextDimension(text: &[]u8): TextDimension;
export fn countLines(s: &[]u8): usize;
export fn countTabs(s: &[]u8): usize;
export class LinesIter {
    text: &[]u8,
    pos: usize,
    finished: bool,
    fn init(text: &[]u8): LinesIter;
    fn next(_: auto): (&[]u8)?;
    fn count(_: auto): usize;
}

export class StdLinesIter {
    text: &[]u8,
    pos: usize,
    fn init(text: &[]u8): StdLinesIter;
    fn next(_: auto): (&[]u8)?;
}

export fn getLines(text: &[]u8): LinesIter;
export fn getLineAt(text: &[]u8, index: usize): &[]u8;
export fn replaceTab(alloc: std.mem.Allocator, text: &[]u8, n: usize): ![]u8;
export fn trimText(text: &[]u8): &[]u8;
export fn isBlankLine(text: &[]u8): bool;
export fn isWhitespaceByte(b: u8): bool;
export fn writeChar(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), c: u21): !void;
export fn repeatChar(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), c: u21, n: usize): !void;
export class EmptyLinesCount {
    total: usize,
    at_start: usize,
    at_end: usize,
}

export fn countEmptyLines(cell: &[]u8): EmptyLinesCount;
export fn textWidthWithTrim(text: &[]u8, trim: bool): usize;
export class NoColor {
    fn init(): NoColor;
    fn default(): NoColor;
    fn isEmpty(): bool;
    fn fmtAnsiPrefix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn fmtAnsiSuffix(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn asAnsiStr(): ANSIStr;
}

export class NoColors {
    fn init(): NoColors;
    fn default(): NoColors;
    fn getColor(pos: Position): ANSIStr?;
    fn isEmpty(): bool;
    fn view(): ColorsView;
}

export class ColorMap {
    map: std.AutoHashMapUnmanaged(Position, ANSIBuf),
    fn init(): ColorMap;
    fn default(): ColorMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, pos: Position, color: ANSIBuf): !void;
    fn insertStr(_: auto, alloc: std.mem.Allocator, pos: Position, prefix: &[]u8, suffix: &[]u8): !void;
    fn remove(_: auto, alloc: std.mem.Allocator, pos: Position): bool;
    fn getColor(pos: Position): ANSIStr?;
    fn get(pos: Position): ANSIBuf?;
    fn isEmpty(): bool;
    fn count(): usize;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn view(_: auto): ColorsView;
}

export class StaticColorMap {
    map: std.AutoHashMapUnmanaged(Position, ANSIStr),
    fn init(): StaticColorMap;
    fn default(): StaticColorMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, pos: Position, color: ANSIStr): !void;
    fn remove(_: auto, pos: Position): bool;
    fn getColor(pos: Position): ANSIStr?;
    fn isEmpty(): bool;
    fn count(): usize;
    fn view(_: auto): ColorsView;
}

export class EntityColorMap {
    global: ANSIBuf?,
    columns: std.AutoHashMapUnmanaged(usize, ANSIBuf?),
    rows: std.AutoHashMapUnmanaged(usize, ANSIBuf?),
    cells: std.AutoHashMapUnmanaged(Position, ANSIBuf?),
    fn init(): EntityColorMap;
    fn default(): EntityColorMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, entity: Entity, value: ANSIBuf?): !void;
    fn putCell(_: auto, alloc: std.mem.Allocator, pos: Position, value: ANSIBuf?): !void;
    fn remove(_: auto, alloc: std.mem.Allocator, entity: Entity);
    fn getColor(pos: Position): ANSIStr?;
    fn isEmpty(): bool;
    fn view(_: auto): ColorsView;
}

export enum ColorsViewTag {
    Empty,
    Map,
    StaticMap,
    EntityMap
}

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

export enum EntityTag {
    Global,
    Column,
    Row,
    Cell
}

export class EntityIterator {
    entity: Entity,
    count_rows: usize,
    count_cols: usize,
    i: usize,
    j: usize,
    fn init(entity: Entity, count_rows: usize, count_cols: usize): EntityIterator;
    fn next(_: auto): Position?;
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

export enum OffsetTag {
    Start,
    End
}

export class Formatting {
    horizontal_trim: bool,
    vertical_trim: bool,
    allow_lines_alignment: bool,
    fn init(horizontal_trim: bool, vertical_trim: bool, lines_alignment: bool): Formatting;
    fn default(): Formatting;
    fn eql(other: Formatting): bool;
}

export fn Sides(comptime T: type): type;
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

export fn Border(comptime T: type): type;
export fn Borders(comptime T: type): type;
export fn asciiBorders(): BordersChar;
export fn modernBorders(): BordersChar;
export fn HorizontalLine(comptime T: type): type;
export fn VerticalLine(comptime T: type): type;
export fn bordersAnsiStrToBufView(b: BordersAnsiStr): BordersAnsiBuf;
export fn sidesAnsiStrToOptBufView(s: SidesAnsiStr): SidesOptAnsiBuf;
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

export fn EntityMap(comptime T: type): type;
export class GridShape {
    count_rows: usize,
    count_cols: usize,
    fn init(count_rows: usize, count_cols: usize): GridShape;
}

export class BordersLayout {
    left: bool,
    right: bool,
    top: bool,
    bottom: bool,
    horizontals: std.AutoHashMapUnmanaged(usize, void),
    verticals: std.AutoHashMapUnmanaged(usize, void),
    fn init(): BordersLayout;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
}

export fn BordersMap(comptime T: type): type;
export fn BordersConfig(comptime T: type): type;
export class PosOffsetKey {
    pos: Position,
    is_end: bool,
    offset: usize,
    fn init(pos: Position, off: Offset): PosOffsetKey;
}

export class MarginIndent {
    indent: Indent,
    offset: Offset,
    color: ANSIBuf?,
    fn default(): MarginIndent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MarginSides {
    top: MarginIndent,
    bottom: MarginIndent,
    left: MarginIndent,
    right: MarginIndent,
    fn default(): MarginSides;
    fn deinit(_: auto, alloc: std.mem.Allocator);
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

export class StrWithWidth {
    text: &[]u8,
    width: usize,
    fn init(text: &[]u8, width: usize): StrWithWidth;
    fn fromStr(text: &[]u8): StrWithWidth;
    fn empty(): StrWithWidth;
    fn eql(other: StrWithWidth): bool;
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

export class DimensionView {
    widths: &[]usize,
    heights: &[]usize,
    default_height: usize,
    fn init(widths: &[]usize, heights: &[]usize): DimensionView;
    fn widthsOnly(widths: &[]usize): DimensionView;
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
}

export class StaticDimension {
    width: std.ArrayList(usize),
    height: std.ArrayList(usize),
    fn init(alloc: std.mem.Allocator, widths: &[]usize, heights: &[]usize): !StaticDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
    fn view(): DimensionView;
}

export class DimensionPair {
    widths: std.ArrayList(usize),
    heights: std.ArrayList(usize),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CompactGridDimension {
    width: std.ArrayList(usize),
    fn init(): CompactGridDimension;
    fn default(): CompactGridDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
    fn view(): DimensionView;
    fn estimate(_: auto, alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !void;
    fn estimateVec(_: auto, alloc: std.mem.Allocator, records: &VecRecords, cfg: CompactConfig): !void;
    fn calcHeight(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !std.ArrayList(usize);
    fn calcWidth(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !std.ArrayList(usize);
    fn calcDimension(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !DimensionPair;
}

export class IterGridDimension {
    width: std.ArrayList(usize),
    height: std.ArrayList(usize),
    fn init(): IterGridDimension;
    fn default(): IterGridDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
    fn view(): DimensionView;
    fn estimate(_: auto, alloc: std.mem.Allocator, records: IterRecords, cfg: &SpannedConfig): !void;
    fn calcHeight(alloc: std.mem.Allocator, records: IterRecords, cfg: &SpannedConfig): !std.ArrayList(usize);
    fn calcWidth(alloc: std.mem.Allocator, records: IterRecords, cfg: &SpannedConfig): !std.ArrayList(usize);
    fn widthTotal(alloc: std.mem.Allocator, records: IterRecords, cfg: &SpannedConfig): !usize;
    fn heightTotal(alloc: std.mem.Allocator, records: IterRecords, cfg: &SpannedConfig): !usize;
}

export class PeekableGridDimension {
    width: std.ArrayList(usize),
    height: std.ArrayList(usize),
    fn init(): PeekableGridDimension;
    fn default(): PeekableGridDimension;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getWidth(column: usize): usize;
    fn getHeight(row: usize): usize;
    fn view(): DimensionView;
    fn estimate(_: auto, alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !void;
    fn calcHeight(alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !std.ArrayList(usize);
    fn calcWidth(alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !std.ArrayList(usize);
    fn calcDimension(alloc: std.mem.Allocator, records: &VecRecords, cfg: &SpannedConfig): !DimensionPair;
}

export class CompactGrid {
    records: IterRecords,
    config: CompactConfig,
    dimension: DimensionView,
    colors: ColorsView,
    fn init(records: IterRecords, config: CompactConfig, dimension: DimensionView, colors: ColorsView): CompactGrid;
    fn withColors(colors: ColorsView): CompactGrid;
    fn build(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class PeekableGrid {
    records: &VecRecords,
    config: &SpannedConfig,
    dimension: DimensionView,
    colors: ColorsView,
    fn init(records: &VecRecords, config: &SpannedConfig, dimension: DimensionView, colors: ColorsView): PeekableGrid;
    fn withColors(colors: ColorsView): PeekableGrid;
    fn build(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class IterGrid {
    records: IterRecords,
    config: &SpannedConfig,
    dimension: DimensionView,
    colors: ColorsView,
    fn init(records: IterRecords, config: &SpannedConfig, dimension: DimensionView, colors: ColorsView): IterGrid;
    fn withColors(colors: ColorsView): IterGrid;
    fn build(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export class TypewriterVTable {
    startFn: (&mut anyopaque, std.mem.Allocator) => void ! AnyErr,
    finishFn: (&mut anyopaque, std.mem.Allocator) => void ! AnyErr,
    resetFn: (&mut anyopaque, std.mem.Allocator) => void ! AnyErr,
    writeStrFn: (&mut anyopaque, std.mem.Allocator, &[]u8, usize) => void ! AnyErr,
    writeCharFn: (&mut anyopaque, std.mem.Allocator, u21) => void ! AnyErr,
    colorizeStartFn: (&mut anyopaque, std.mem.Allocator, ANSIStr) => void ! AnyErr,
    colorizeStopFn: (&mut anyopaque, std.mem.Allocator, ANSIStr) => void ! AnyErr,
}

export class Typewriter {
    ctx: &mut anyopaque,
    vtable: &TypewriterVTable,
    fn init(ctx: &mut anyopaque, vtable: &TypewriterVTable): Typewriter;
    fn start(alloc: std.mem.Allocator): !void;
    fn finish(alloc: std.mem.Allocator): !void;
    fn reset(alloc: std.mem.Allocator): !void;
    fn writeStr(alloc: std.mem.Allocator, text: &[]u8, width: usize): !void;
    fn writeChar(alloc: std.mem.Allocator, c: u21): !void;
    fn colorizeStart(alloc: std.mem.Allocator, color: ANSIStr): !void;
    fn colorizeStop(alloc: std.mem.Allocator, color: ANSIStr): !void;
}

export class StringTypewriter {
    buf: std.ArrayList(u8),
    fn init(): StringTypewriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn items(): &[]u8;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn typewriter(_: auto): Typewriter;
}

export class RecordingTypewriter {
    buf: std.ArrayList(u8),
    start_calls: usize,
    finish_calls: usize,
    reset_calls: usize,
    write_str_calls: usize,
    write_char_calls: usize,
    color_start_calls: usize,
    color_stop_calls: usize,
    fn init(): RecordingTypewriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn items(): &[]u8;
    fn typewriter(_: auto): Typewriter;
}

export class WritableGrid {
    records: &VecRecords,
    config: &SpannedConfig,
    dimension: DimensionView,
    colors: ColorsView,
    fn init(records: &VecRecords, config: &SpannedConfig, dimension: DimensionView, colors: ColorsView): WritableGrid;
    fn withColors(colors: ColorsView): WritableGrid;
    fn build(alloc: std.mem.Allocator, tw: Typewriter): !void;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

