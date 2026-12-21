import { Schema, Node, Fragment, ResolvedPos } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import { TableError, tableNodeTypes, cellColspan, cellRowspan } from "./schema.cp";
import { TableMap, Rect } from "./tablemap.cp";
import { findTable } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct MoveTableRowOptions {
    pub from_row: usize = 0,
    pub to_row: usize = 0,
    pub pos: usize = 0,
}

pub struct MoveTableColumnOptions {
    pub from_col: usize = 0,
    pub to_col: usize = 0,
    pub pos: usize = 0,
}

pub struct TableGrid {
    pub rows: usize = 0,
    pub cols: usize = 0,
    pub cells: []Node? = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.cells.len) {
            const idx = @as(usize, @intCast(i));
            if (n := _.cells[idx]) {
                let tmp = n;
                tmp.deinit(allocator);
                _.cells[idx] = null;
            }
        }
        if (_.cells.len > 0) unsafe { allocator.free(_.cells); }
        _.cells = [];
        _.rows = 0;
        _.cols = 0;
    }

    pub fn get(row: usize, col: usize): Node? {
        if (row >= _.rows || col >= _.cols) return null;
        return _.cells[row * _.cols + col];
    }

    pub fn set(*_, row: usize, col: usize, val: Node?) {
        if (row < _.rows && col < _.cols) {
            _.cells[row * _.cols + col] = val;
        }
    }
}

/// Convert a table Node into a 2D TableGrid where each cell occupies its top-left slot
/// (spanned continuation slots are null).
pub fn convertTableNodeToArrayOfRows(allocator: std.mem.Allocator, table: *const Node): !TableGrid {
    let map = try TableMap.compute(allocator, table);
    defer map.deinit(allocator);
    let cells = try unsafe { allocator.alloc(Node?, map.width * map.height) };
    for (i of 0..cells.len) cells[@as(usize, @intCast(i))] = null;

    let grid = TableGrid{ rows: map.height, cols: map.width, cells: cells };
    errdefer grid.deinit(allocator);

    let r: usize = 0;
    while (r < map.height) {
        let c: usize = 0;
        while (c < map.width) {
            const pos = map.map[r * map.width + c];
            const is_left_dup = c > 0 && map.map[r * map.width + (c - 1)] == pos;
            const is_top_dup = r > 0 && map.map[(r - 1) * map.width + c] == pos;
            if (!is_left_dup && !is_top_dup) {
                if (cell := table.nodeAt(pos)) {
                    grid.set(r, c, try cell.clone(allocator));
                }
            }
            c += 1;
        }
        r += 1;
    }
    return grid;
}

/// Reconstruct a table Node from a 2D TableGrid.
pub fn convertArrayOfRowsToTableNode(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    table: *const Node,
    grid: *const TableGrid,
): !Node {
    const types = tableNodeTypes(schema);
    let row_nodes = ManagedVec<Node>.init(allocator);
    defer {
        for (i of 0..row_nodes.items.len) row_nodes.items[@as(usize, @intCast(i))].deinit(allocator);
        row_nodes.deinit();
    }
    let r: usize = 0;
    while (r < grid.rows) {
        let row_cells = ManagedVec<Node>.init(allocator);
        defer {
            for (i of 0..row_cells.items.len) row_cells.items[@as(usize, @intCast(i))].deinit(allocator);
            row_cells.deinit();
        }
        let c: usize = 0;
        while (c < grid.cols) {
            if (cell := grid.get(r, c)) {
                try row_cells.push(try cell.clone(allocator));
            }
            c += 1;
        }
        let rfrag = try Fragment.fromSlice(allocator, row_cells.items);
        defer rfrag.deinit(allocator);
        try row_nodes.push(try Node.create(allocator, schema, types.row, null, rfrag, null));
        r += 1;
    }
    let tfrag = try Fragment.fromSlice(allocator, row_nodes.items);
    defer tfrag.deinit(allocator);
    return try Node.create(allocator, schema, table.type_name, table.attrs, tfrag, table.marks);
}

/// Move a row from `from_row` to `to_row` within a TableGrid (in-place permutation).
pub fn moveRowInGrid(allocator: std.mem.Allocator, grid: *TableGrid, from_row: usize, to_row: usize): !void {
    if (from_row >= grid.rows || to_row >= grid.rows || from_row == to_row) return;
    let saved = try unsafe { allocator.alloc(Node?, grid.cols) };
    defer { unsafe { allocator.free(saved); } }
    let c: usize = 0;
    while (c < grid.cols) {
        saved[c] = grid.cells[from_row * grid.cols + c];
        c += 1;
    }
    if (from_row < to_row) {
        let r = from_row;
        while (r < to_row) {
            c = 0;
            while (c < grid.cols) {
                grid.cells[r * grid.cols + c] = grid.cells[(r + 1) * grid.cols + c];
                c += 1;
            }
            r += 1;
        }
    } else {
        let r = from_row;
        while (r > to_row) {
            c = 0;
            while (c < grid.cols) {
                grid.cells[r * grid.cols + c] = grid.cells[(r - 1) * grid.cols + c];
                c += 1;
            }
            r -= 1;
        }
    }
    c = 0;
    while (c < grid.cols) {
        grid.cells[to_row * grid.cols + c] = saved[c];
        c += 1;
    }
}

/// Move a column from `from_col` to `to_col` within a TableGrid (in-place permutation).
pub fn moveColumnInGrid(grid: *TableGrid, from_col: usize, to_col: usize) {
    if (from_col >= grid.cols || to_col >= grid.cols || from_col == to_col) return;
    let r: usize = 0;
    while (r < grid.rows) {
        const saved = grid.cells[r * grid.cols + from_col];
        if (from_col < to_col) {
            let c = from_col;
            while (c < to_col) {
                grid.cells[r * grid.cols + c] = grid.cells[r * grid.cols + (c + 1)];
                c += 1;
            }
        } else {
            let c = from_col;
            while (c > to_col) {
                grid.cells[r * grid.cols + c] = grid.cells[r * grid.cols + (c - 1)];
                c -= 1;
            }
        }
        grid.cells[r * grid.cols + to_col] = saved;
        r += 1;
    }
}

/// Command to move a table row from `opts.from_row` to `opts.to_row`.
pub fn moveTableRow(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, opts: MoveTableRowOptions): !bool {
    if (opts.from_row == opts.to_row) return false;
    let rp = try ResolvedPos.resolve(allocator, &tr.doc, opts.pos);
    defer rp.deinit(allocator);
    const tbl = findTable(schema, &rp) orelse return false;
    let grid = try convertTableNodeToArrayOfRows(allocator, tbl.node);
    defer grid.deinit(allocator);
    if (opts.from_row >= grid.rows || opts.to_row >= grid.rows) return false;

    try moveRowInGrid(allocator, &grid, opts.from_row, opts.to_row);
    let new_table = try convertArrayOfRowsToTableNode(allocator, schema, tbl.node, &grid);
    defer new_table.deinit(allocator);
    const arr: [1]Node = [new_table];
    let frag = try Fragment.fromSlice(allocator, &arr);
    defer frag.deinit(allocator);
    try tr.replaceWith(allocator, tbl.pos, tbl.pos + tbl.node.nodeSize(), frag);
    return true;
}

/// Command to move a table column from `opts.from_col` to `opts.to_col`.
pub fn moveTableColumn(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, opts: MoveTableColumnOptions): !bool {
    if (opts.from_col == opts.to_col) return false;
    let rp = try ResolvedPos.resolve(allocator, &tr.doc, opts.pos);
    defer rp.deinit(allocator);
    const tbl = findTable(schema, &rp) orelse return false;
    let grid = try convertTableNodeToArrayOfRows(allocator, tbl.node);
    defer grid.deinit(allocator);
    if (opts.from_col >= grid.cols || opts.to_col >= grid.cols) return false;

    moveColumnInGrid(&grid, opts.from_col, opts.to_col);
    let new_table = try convertArrayOfRowsToTableNode(allocator, schema, tbl.node, &grid);
    defer new_table.deinit(allocator);
    const arr: [1]Node = [new_table];
    let frag = try Fragment.fromSlice(allocator, &arr);
    defer frag.deinit(allocator);
    try tr.replaceWith(allocator, tbl.pos, tbl.pos + tbl.node.nodeSize(), frag);
    return true;
}
