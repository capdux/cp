// Type definitions for CP

export error TableError { OutOfMemory, NotATable, InvalidCell, InvalidRect, CannotMerge, CannotSplit, InvalidPosition }

export enum TableRole {
    Table,
    Row,
    Cell,
    HeaderCell,
    None
}

export class TableNodesOptions {
    table_group: &[]u8,
    cell_content: &[]u8,
}

export class TableNodeTypes {
    table: &[]u8,
    row: &[]u8,
    cell: &[]u8,
    header_cell: &[]u8,
}

export fn tableRoleOf(schema: &Schema, type_name: &[]u8): TableRole;
export fn tableNodeTypes(schema: &Schema): TableNodeTypes;
export fn isCellRole(role: TableRole): bool;
export fn createTableSchema(allocator: std.mem.Allocator, options: TableNodesOptions): !Schema;
export fn cellColspan(cell: &Node): usize;
export fn cellRowspan(cell: &Node): usize;
export fn addColSpan(allocator: std.mem.Allocator, attrs: Attrs, pos: usize, n: usize): !Attrs;
export fn removeColSpan(allocator: std.mem.Allocator, attrs: Attrs, pos: usize, n: usize): !Attrs;
export fn createEmptyCell(allocator: std.mem.Allocator, schema: &Schema, is_header: bool): !Node;
export fn createTextCell(allocator: std.mem.Allocator, schema: &Schema, text: &[]u8, is_header: bool): !Node;
export fn createTableNode(allocator: std.mem.Allocator, schema: &Schema, rows: usize, cols: usize, with_header_row: bool): !Node;
export class Rect {
    left: usize,
    top: usize,
    right: usize,
    bottom: usize,
    fn eq(other: Rect): bool;
    fn width(): usize;
    fn height(): usize;
}

export enum ProblemKind {
    Collision,
    Missing,
    OverlongRowspan,
    ColWidthMismatch,
    ZeroSized
}

export class Problem {
    kind: ProblemKind,
    row: usize,
    n: usize,
    pos: usize,
}

export enum Direction {
    Horiz,
    Vert
}

export class TableMap {
    width: usize,
    height: usize,
    map: []usize,
    problems: std.ArrayList(Problem),
    fn compute(allocator: std.mem.Allocator, table: &Node): !TableMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasProblems(): bool;
    fn findCell(pos: usize): !Rect;
    fn colCount(pos: usize): !usize;
    fn nextCell(pos: usize, axis: Direction, dir: i32): usize?;
    fn rectBetween(a: usize, b: usize): !Rect;
    fn cellsInRect(allocator: std.mem.Allocator, rect: Rect): ![]usize;
    fn positionAt(row: usize, col: usize, table: &Node): usize;
    fn cellAt(row: usize, col: usize): usize?;
}

export fn mapSince(tr: &Transform, start_step: usize, pos: usize): usize;
export class FindNodeResult {
    node: &Node,
    pos: usize,
    start: usize,
    depth: usize,
}

export class TableRect {
    left: usize,
    top: usize,
    right: usize,
    bottom: usize,
    table_start: usize,
    table: &Node,
    map: TableMap,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn rect(): Rect;
}

export fn cellAround(allocator: std.mem.Allocator, schema: &Schema, rp: &ResolvedPos): !ResolvedPos?;
export fn findCellPos(schema: &Schema, rp: &ResolvedPos): usize?;
export fn findTable(schema: &Schema, rp: &ResolvedPos): FindNodeResult?;
export fn isInTable(schema: &Schema, rp: &ResolvedPos): bool;
export fn pointsAtCell(schema: &Schema, rp: &ResolvedPos): bool;
export fn moveCellForward(allocator: std.mem.Allocator, rp: &ResolvedPos): !ResolvedPos;
export fn inSameTable(schema: &Schema, a: &ResolvedPos, b: &ResolvedPos): bool;
export fn cellNear(allocator: std.mem.Allocator, schema: &Schema, rp: &ResolvedPos): !ResolvedPos?;
export fn findCell(allocator: std.mem.Allocator, schema: &Schema, cell_rp: &ResolvedPos): !Rect?;
export fn nextCell(allocator: std.mem.Allocator, schema: &Schema, cell_rp: &ResolvedPos, axis: Direction, dir: i32): !ResolvedPos?;
export fn selectedRect(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, from_pos: usize, to_pos: usize): !TableRect?;
export fn rowIsHeader(schema: &Schema, map: &TableMap, table: &Node, row: usize): bool;
export fn columnIsHeader(schema: &Schema, map: &TableMap, table: &Node, col: usize): bool;
export class CellBookmark {
    anchor: usize,
    head: usize,
    fn map(mapping: &Mapping): CellBookmark;
    fn resolve(allocator: std.mem.Allocator, schema: &Schema, doc: &Node): !CellSelection;
}

export class CellSelection {
    anchor_cell_pos: usize,
    head_cell_pos: usize,
    table_start: usize,
    rect: Rect,
    cell_positions: []usize,
    fn create(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, anchor_cell_pos: usize, head_cell_pos_opt: usize?): !CellSelection;
    fn colSelection(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, anchor_cell_pos: usize, head_cell_pos_opt: usize?): !CellSelection;
    fn rowSelection(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, anchor_cell_pos: usize, head_cell_pos_opt: usize?): !CellSelection;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isColSelection(tmap: &TableMap): bool;
    fn isRowSelection(tmap: &TableMap): bool;
    fn eq(other: CellSelection): bool;
    fn getBookmark(): CellBookmark;
    fn map(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, mapping: &Mapping): !CellSelection;
    fn content(allocator: std.mem.Allocator, schema: &Schema, doc: &Node): !Slice;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn fixTable(allocator: std.mem.Allocator, schema: &Schema, table: &Node, table_pos: usize, tr: &mut Transform): !bool;
export fn fixTables(allocator: std.mem.Allocator, schema: &Schema, doc: &Node): !Transform?;
export enum ToggleHeaderType {
    Row,
    Column,
    Cell
}

export fn addColumn(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, trect: &TableRect, col: usize): !void;
export fn addColumnBefore(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn addColumnAfter(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn removeColumn(allocator: std.mem.Allocator, tr: &mut Transform, trect: &TableRect, col: usize): !void;
export fn deleteColumn(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn addRow(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, trect: &TableRect, row: usize): !void;
export fn addRowBefore(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn addRowAfter(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn removeRow(allocator: std.mem.Allocator, tr: &mut Transform, trect: &TableRect, row: usize): !void;
export fn deleteRow(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn mergeCells(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn splitCell(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, cell_pos: usize): !bool;
export fn setCellAttr(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize, name: &[]u8, value: AttrValue): !bool;
export fn toggleHeader(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize, kind: ToggleHeaderType): !bool;
export fn toggleHeaderRow(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn toggleHeaderColumn(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn toggleHeaderCell(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, from_pos: usize, to_pos: usize): !bool;
export fn deleteTable(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, pos: usize): !bool;
export fn goToNextCell(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize, dir: i32): !usize?;
export class Area {
    width: usize,
    height: usize,
    rows: []Fragment,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn pastedCells(allocator: std.mem.Allocator, schema: &Schema, slice: Slice): !Area?;
export fn clipCells(allocator: std.mem.Allocator, schema: &Schema, area: &Area, target_width: usize, target_height: usize): !Area;
export fn insertCells(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, table_start: usize, rect: Rect, area: &Area): !void;
export class ColumnResizingOptions {
    handle_width: usize,
    cell_min_width: usize,
    default_cell_min_width: usize,
    last_column_resizable: bool,
}

export class Dragging {
    start_x: i32,
    start_width: usize,
}

export class ResizeState {
    active_handle: i32,
    dragging: Dragging?,
    fn initial(): ResizeState;
    fn isDragging(): bool;
}

export class TableEditingOptions {
    allow_table_node_selection: bool,
}

export fn computeColumnWidths(allocator: std.mem.Allocator, table: &Node, default_min_width: usize): ![]usize;
export class MoveTableRowOptions {
    from_row: usize,
    to_row: usize,
    pos: usize,
}

export class MoveTableColumnOptions {
    from_col: usize,
    to_col: usize,
    pos: usize,
}

export class TableGrid {
    rows: usize,
    cols: usize,
    cells: []Node?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(row: usize, col: usize): Node?;
    fn set(_: auto, row: usize, col: usize, val: Node?);
}

export fn convertTableNodeToArrayOfRows(allocator: std.mem.Allocator, table: &Node): !TableGrid;
export fn convertArrayOfRowsToTableNode(allocator: std.mem.Allocator, schema: &Schema, table: &Node, grid: &TableGrid): !Node;
export fn moveRowInGrid(allocator: std.mem.Allocator, grid: &mut TableGrid, from_row: usize, to_row: usize): !void;
export fn moveColumnInGrid(grid: &mut TableGrid, from_col: usize, to_col: usize);
export fn moveTableRow(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, opts: MoveTableRowOptions): !bool;
export fn moveTableColumn(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, opts: MoveTableColumnOptions): !bool;
export class ColWidths {
    widths: []usize,
    total_width: usize,
    fixed_width: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TableView {
    default_cell_min_width: usize,
    col_widths: ColWidths,
    fn init(allocator: std.mem.Allocator, table: &Node, default_cell_min_width: usize): !TableView;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn update(_: auto, allocator: std.mem.Allocator, table: &Node): !bool;
    fn renderColGroup(allocator: std.mem.Allocator): !DomNode;
    fn renderTableHtml(allocator: std.mem.Allocator, schema: &Schema, table: &Node): ![]u8;
}

export fn updateColumnsOnResize(allocator: std.mem.Allocator, table: &Node, cell_min_width: usize, override_col: usize?, override_value: usize): !ColWidths;
export fn deleteCellSelection(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, sel: &CellSelection): !bool;
export fn handlePaste(allocator: std.mem.Allocator, schema: &Schema, tr: &mut Transform, pos: usize, slice: Slice): !bool;
export fn cellSelectionFromJson(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, json: &[]u8): !CellSelection?;
