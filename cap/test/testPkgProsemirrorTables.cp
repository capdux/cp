import {
    Node,
    Fragment,
    AttrValue,
    DOMParser,
    ParseOptions,
} from "../../packages/prosemirror-model/src/index.cp";
import { Transform } from "../../packages/prosemirror-transform/src/index.cp";
import {
    TableNodesOptions,
    createTableSchema,
    createTableNode,
    TableMap,
    Direction,
    CellSelection,
    fixTables,
    addColumnAfter,
    deleteColumn,
    addRowAfter,
    deleteRow,
    mergeCells,
    splitCell,
    toggleHeaderRow,
    deleteTable,
    goToNextCell,
    MoveTableRowOptions,
    MoveTableColumnOptions,
    moveTableRow,
    moveTableColumn,
    TableView,
    deleteCellSelection,
    cellSelectionFromJson,
    rowIsHeader,
} from "../../packages/prosemirror-tables/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Create table schema & 2x3 table with header row
    let schema = try createTableSchema(allocator, TableNodesOptions{});
    defer schema.deinit(allocator);
    let tbl = try createTableNode(allocator, &schema, 2, 3, true);
    defer tbl.deinit(allocator);
    const tarr: [1]Node = [tbl];
    let dfrag = try Fragment.fromSlice(allocator, &tarr);
    defer dfrag.deinit(allocator);
    let doc = try Node.create(allocator, &schema, "doc", null, dfrag, null);
    defer doc.deinit(allocator);
    try doc.check(&schema);

    // 2. TableMap geometry & navigation
    let map = try TableMap.compute(allocator, doc.firstChild().?);
    defer map.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 3), map.width);
    try std.testing.expectEqual(@as(usize, 2), map.height);
    try std.testing.expect(!map.hasProblems());
    try std.testing.expect(rowIsHeader(&schema, &map, doc.firstChild().?, 0));
    try std.testing.expect(!rowIsHeader(&schema, &map, doc.firstChild().?, 1));

    const c00 = map.cellAt(0, 0).?;
    const c01 = map.cellAt(0, 1).?;
    const c10 = map.cellAt(1, 0).?;
    try std.testing.expectEqual(c01, map.nextCell(c00, Direction.Horiz, 1).?);
    try std.testing.expectEqual(c10, map.nextCell(c00, Direction.Vert, 1).?);

    // 3. Transform commands: addColumnAfter, addRowAfter, deleteColumn, deleteRow
    let tr = try Transform.init(allocator, &schema, doc);
    defer tr.deinit(allocator);

    // Put cursor inside first cell (doc=0, table=0..N, row0=1, cell0=2, p=3 -> pos 4)
    const first_cell_inner: usize = 4;
    try std.testing.expect(try addColumnAfter(allocator, &schema, &tr, first_cell_inner, first_cell_inner));
    {
        let m2 = try TableMap.compute(allocator, tr.doc.firstChild().?);
        defer m2.deinit(allocator);
        try std.testing.expectEqual(@as(usize, 4), m2.width);
        try std.testing.expectEqual(@as(usize, 2), m2.height);
    }

    try std.testing.expect(try addRowAfter(allocator, &schema, &tr, first_cell_inner, first_cell_inner));
    {
        let m3 = try TableMap.compute(allocator, tr.doc.firstChild().?);
        defer m3.deinit(allocator);
        try std.testing.expectEqual(@as(usize, 4), m3.width);
        try std.testing.expectEqual(@as(usize, 3), m3.height);
    }

    try std.testing.expect(try deleteColumn(allocator, &schema, &tr, first_cell_inner, first_cell_inner));
    try std.testing.expect(try deleteRow(allocator, &schema, &tr, first_cell_inner, first_cell_inner));
    {
        let m4 = try TableMap.compute(allocator, tr.doc.firstChild().?);
        defer m4.deinit(allocator);
        try std.testing.expectEqual(@as(usize, 3), m4.width);
        try std.testing.expectEqual(@as(usize, 2), m4.height);
    }

    // 4. CellSelection, JSON round-trip, mergeCells & splitCell
    let m_cur = try TableMap.compute(allocator, tr.doc.firstChild().?);
    defer m_cur.deinit(allocator);
    const abs_c00 = 1 + m_cur.cellAt(0, 0).?;
    const abs_c01 = 1 + m_cur.cellAt(0, 1).?;
    let csel = try CellSelection.create(allocator, &schema, &tr.doc, abs_c00, abs_c01);
    defer csel.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 2), csel.cell_positions.len);
    const csel_json = try csel.toJson(allocator);
    defer allocator.free(csel_json);
    let csel_rt = (try cellSelectionFromJson(allocator, &schema, &tr.doc, csel_json)).?;
    defer csel_rt.deinit(allocator);
    try std.testing.expect(csel.eq(csel_rt));

    // Merge first two cells in row 0, then split back
    try std.testing.expect(try mergeCells(allocator, &schema, &tr, abs_c00 + 2, abs_c01 + 2));
    {
        let mm = try TableMap.compute(allocator, tr.doc.firstChild().?);
        defer mm.deinit(allocator);
        try std.testing.expectEqual(@as(usize, 3), mm.width);
        try std.testing.expectEqual(mm.cellAt(0, 0).?, mm.cellAt(0, 1).?);
    }
    try std.testing.expect(try splitCell(allocator, &schema, &tr, abs_c00 + 2));
    {
        let ms = try TableMap.compute(allocator, tr.doc.firstChild().?);
        defer ms.deinit(allocator);
        try std.testing.expect(ms.cellAt(0, 0).? != ms.cellAt(0, 1).?);
    }

    // 5. Toggle header row, moveTableRow, moveTableColumn, TableView, deleteCellSelection
    try std.testing.expect(try toggleHeaderRow(allocator, &schema, &tr, abs_c00 + 2, abs_c00 + 2));
    try std.testing.expect(try moveTableRow(allocator, &schema, &tr, MoveTableRowOptions{ from_row: 0, to_row: 1, pos: abs_c00 + 2 }));
    try std.testing.expect(try moveTableColumn(allocator, &schema, &tr, MoveTableColumnOptions{ from_col: 0, to_col: 2, pos: abs_c00 + 2 }));

    let tv = try TableView.init(allocator, tr.doc.firstChild().?, 120);
    defer tv.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 360), tv.col_widths.total_width);

    // 6. fixTables on a malformed table (short row missing a cell)
    let parser = try DOMParser.fromSchema(allocator, &schema);
    defer parser.deinit(allocator);
    let bad_doc = try parser.parseHtml(allocator, "<table><tr><td><p>A</p></td><td><p>B</p></td></tr><tr><td><p>C</p></td></tr></table>", ParseOptions{});
    defer bad_doc.deinit(allocator);
    let fixed_tr = (try fixTables(allocator, &schema, &bad_doc)).?;
    defer fixed_tr.deinit(allocator);
    let fixed_map = try TableMap.compute(allocator, fixed_tr.doc.firstChild().?);
    defer fixed_map.deinit(allocator);
    try std.testing.expect(!fixed_map.hasProblems());
    try std.testing.expectEqual(@as(usize, 2), fixed_map.width);
    try std.testing.expectEqual(@as(usize, 2), fixed_map.height);

    // 7. goToNextCell & deleteTable
    const next_c = try goToNextCell(allocator, &schema, &tr.doc, abs_c00 + 2, 1);
    try std.testing.expect(next_c != null);
    try std.testing.expect(try deleteTable(allocator, &schema, &tr, abs_c00 + 2));
    try std.testing.expectEqual(@as(usize, 0), tr.doc.childCount());
}
