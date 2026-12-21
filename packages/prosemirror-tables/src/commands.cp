import { Schema, Node, Fragment, Attrs, AttrValue, ResolvedPos } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import {
    TableError,
    TableRole,
    tableRoleOf,
    tableNodeTypes,
    createEmptyCell,
    cellColspan,
    cellRowspan,
    addColSpan,
    removeColSpan,
} from "./schema.cp";
import { TableMap, Rect, Direction } from "./tablemap.cp";
import { TableRect, selectedRect, rowIsHeader, columnIsHeader, findTable, findCellPos, nextCell , mapSince } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub enum ToggleHeaderType {
    Row,
    Column,
    Cell,
}

/// Add a column at column index `col` in the table described by `trect`.
pub fn addColumn(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, trect: *const TableRect, col: usize): !void {
    const base_step = tr.mapping.maps.items.len;
    const map = &trect.map;
    let ref_col: usize? = null;
    if (col > 0 && col < map.width) ref_col = col - 1;
    else if (col == 0 && map.width > 0) ref_col = 0;

    let row: usize = 0;
    while (row < map.height) {
        const index = row * map.width + col;
        // Check if a cell spans across `col`
        if (col > 0 && col < map.width && map.map[index - 1] == map.map[index]) {
            const cell_pos = map.map[index];
            const abs_pos = mapSince(tr, base_step, trect.table_start + cell_pos);
            if (cell := tr.doc.nodeAt(abs_pos)) {
                let next_attrs = try addColSpan(allocator, cell.attrs, col - (map.colCount(cell_pos) catch 0), 1);
                defer next_attrs.deinit(allocator);
                try tr.setNodeMarkup(allocator, abs_pos, null, next_attrs);
                row += cellRowspan(cell);
                continue;
            }
        }
        let is_hdr = false;
        if (rc := ref_col) {
            if (ref_cell := trect.table.nodeAt(map.map[row * map.width + rc])) {
                is_hdr = tableRoleOf(schema, ref_cell.type_name) == TableRole.HeaderCell;
            }
        }
        const insert_rel = map.positionAt(row, col, trect.table);
        const abs_insert = mapSince(tr, base_step, trect.table_start + insert_rel);
        let new_cell = try createEmptyCell(allocator, schema, is_hdr);
        defer new_cell.deinit(allocator);
        try tr.insertNode(allocator, abs_insert, new_cell);
        row += 1;
    }
}

pub fn addColumnBefore(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    try addColumn(allocator, schema, tr, &trect, trect.left);
    return true;
}

pub fn addColumnAfter(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    try addColumn(allocator, schema, tr, &trect, trect.right);
    return true;
}

/// Remove column `col` from the table described by `trect`.
pub fn removeColumn(allocator: std.mem.Allocator, tr: *Transform, trect: *const TableRect, col: usize): !void {
    const base_step = tr.mapping.maps.items.len;
    const map = &trect.map;
    let row: usize = 0;
    while (row < map.height) {
        const cell_pos = map.map[row * map.width + col];
        const cell = trect.table.nodeAt(cell_pos) orelse {
            row += 1;
            continue;
        };
        const cs = cellColspan(cell);
        const rs = cellRowspan(cell);
        const abs_pos = mapSince(tr, base_step, trect.table_start + cell_pos);
        if (cs > 1) {
            let next_attrs = try removeColSpan(allocator, cell.attrs, 0, 1);
            defer next_attrs.deinit(allocator);
            try tr.setNodeMarkup(allocator, abs_pos, null, next_attrs);
        } else {
            const mapped_end = mapSince(tr, base_step, trect.table_start + cell_pos + cell.nodeSize());
            try tr.deleteRange(allocator, abs_pos, mapped_end);
        }
        row += rs;
    }
}

pub fn deleteColumn(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    if (trect.left == 0 && trect.right == trect.map.width) return false;
    let col = trect.right;
    while (col > trect.left) {
        col -= 1;
        try removeColumn(allocator, tr, &trect, col);
    }
    return true;
}

/// Add a row at row index `row` in the table described by `trect`.
pub fn addRow(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, trect: *const TableRect, row: usize): !void {
    const base_step = tr.mapping.maps.items.len;
    const types = tableNodeTypes(schema);
    const map = &trect.map;
    let row_pos = trect.table_start;
    let r: usize = 0;
    while (r < row && r < trect.table.childCount()) {
        row_pos += trect.table.maybeChild(r).?.nodeSize();
        r += 1;
    }

    let cells = ManagedVec<Node>.init(allocator);
    defer {
        for (i of 0..cells.items.len) cells.items[@as(usize, @intCast(i))].deinit(allocator);
        cells.deinit();
    }

    let col: usize = 0;
    while (col < map.width) {
        // Check if a cell spans vertically across `row`
        if (row > 0 && row < map.height && map.map[(row - 1) * map.width + col] == map.map[row * map.width + col]) {
            const cell_pos = map.map[row * map.width + col];
            const abs_pos = mapSince(tr, base_step, trect.table_start + cell_pos);
            if (cell := tr.doc.nodeAt(abs_pos)) {
                const next_rs = cellRowspan(cell) + 1;
                try tr.setNodeAttribute(allocator, abs_pos, "rowspan", AttrValue.initInt(@as(i64, @intCast(next_rs))));
                col += cellColspan(cell);
                continue;
            }
        }
        try cells.push(try createEmptyCell(allocator, schema, false));
        col += 1;
    }

    let rfrag = try Fragment.fromSlice(allocator, cells.items);
    defer rfrag.deinit(allocator);
    let new_row = try Node.create(allocator, schema, types.row, null, rfrag, null);
    defer new_row.deinit(allocator);
    const mapped_pos = mapSince(tr, base_step, row_pos);
    try tr.insertNode(allocator, mapped_pos, new_row);
}

pub fn addRowBefore(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    try addRow(allocator, schema, tr, &trect, trect.top);
    return true;
}

pub fn addRowAfter(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    try addRow(allocator, schema, tr, &trect, trect.bottom);
    return true;
}

/// Remove row `row` from the table described by `trect`.
pub fn removeRow(allocator: std.mem.Allocator, tr: *Transform, trect: *const TableRect, row: usize): !void {
    const base_step = tr.mapping.maps.items.len;
    let row_pos: usize = 0;
    let r: usize = 0;
    while (r < row && r < trect.table.childCount()) {
        row_pos += trect.table.maybeChild(r).?.nodeSize();
        r += 1;
    }
    const target_row = trect.table.maybeChild(row) orelse return;
    const abs_from = mapSince(tr, base_step, trect.table_start + row_pos);
    const abs_to = mapSince(tr, base_step, trect.table_start + row_pos + target_row.nodeSize());
    try tr.deleteRange(allocator, abs_from, abs_to);
}

pub fn deleteRow(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    if (trect.top == 0 && trect.bottom == trect.map.height) return false;
    let row = trect.bottom;
    while (row > trect.top) {
        row -= 1;
        try removeRow(allocator, tr, &trect, row);
    }
    return true;
}

/// Merge all cells in the selected rectangle into the top-left cell.
pub fn mergeCells(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    const base_step = tr.mapping.maps.items.len;
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    const r = trect.rect();
    if (r.width() <= 1 && r.height() <= 1) return false;

    const cells = try trect.map.cellsInRect(allocator, r);
    defer { unsafe { allocator.free(cells); } }
    if (cells.len <= 1) return false;

    const first_rel = cells[0];
    let merged_content = Fragment.empty();
    defer merged_content.deinit(allocator);

    // Collect non-empty content from all cells in the rect
    for (cpos of cells) {
        if (cell := trect.table.nodeAt(cpos)) {
            const txt = try cell.textContent(allocator);
            defer { unsafe { allocator.free(txt); } }
            if (txt.len > 0 || merged_content.childCount() == 0) {
                let next = try merged_content.append(allocator, cell.content);
                merged_content.deinit(allocator);
                merged_content = next;
            }
        }
    }

    // Delete all cells except the first (in reverse order so positions stay clean)
    let i = cells.len;
    while (i > 1) {
        i -= 1;
        const cpos = cells[i];
        if (cell := trect.table.nodeAt(cpos)) {
            const a_from = mapSince(tr, base_step, trect.table_start + cpos);
            const a_to = mapSince(tr, base_step, trect.table_start + cpos + cell.nodeSize());
            try tr.deleteRange(allocator, a_from, a_to);
        }
    }

    // Update the first cell's colspan, rowspan, and merged content
    const first_abs = mapSince(tr, base_step, trect.table_start + first_rel);
    if (first_cell := tr.doc.nodeAt(first_abs)) {
        let next_attrs = try first_cell.attrs.clone(allocator);
        defer next_attrs.deinit(allocator);
        try next_attrs.setInt(allocator, "colspan", @as(i64, @intCast(r.width())));
        try next_attrs.setInt(allocator, "rowspan", @as(i64, @intCast(r.height())));
        let updated = try Node.create(allocator, schema, first_cell.type_name, next_attrs, merged_content, first_cell.marks);
        defer updated.deinit(allocator);
        const arr: [1]Node = [updated];
        let ufrag = try Fragment.fromSlice(allocator, &arr);
        defer ufrag.deinit(allocator);
        try tr.replaceWith(allocator, first_abs, first_abs + first_cell.nodeSize(), ufrag);
    }
    return true;
}

/// Split a merged cell (colspan > 1 or rowspan > 1) back into individual 1x1 cells.
pub fn splitCell(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, cell_pos: usize): !bool {
    const base_step = tr.mapping.maps.items.len;
    let rp = try ResolvedPos.resolve(allocator, &tr.doc, cell_pos);
    defer rp.deinit(allocator);
    const tbl = findTable(schema, &rp) orelse return false;
    const cpos = findCellPos(schema, &rp) orelse cell_pos;
    const cell = tr.doc.nodeAt(cpos) orelse return false;
    const cs = cellColspan(cell);
    const rs = cellRowspan(cell);
    if (cs == 1 && rs == 1) return false;

    const is_hdr = tableRoleOf(schema, cell.type_name) == TableRole.HeaderCell;
    let map = try TableMap.compute(allocator, tbl.node);
    defer map.deinit(allocator);
    const rect = map.findCell(cpos - tbl.start) catch return false;

    // Reset original cell to 1x1
    let base_attrs = try cell.attrs.clone(allocator);
    defer base_attrs.deinit(allocator);
    try base_attrs.setInt(allocator, "colspan", 1);
    try base_attrs.setInt(allocator, "rowspan", 1);
    try tr.setNodeMarkup(allocator, cpos, null, base_attrs);

    // Insert missing cells in each spanned row
    let row = rect.top;
    while (row < rect.bottom) {
        const count = if (row == rect.top) cs - 1 else cs;
        if (count > 0) {
            const insert_col = if (row == rect.top) rect.left + 1 else rect.left;
            const rel_pos = map.positionAt(row, insert_col, tbl.node);
            const abs_pos = mapSince(tr, base_step, tbl.start + rel_pos);
            let extra = ManagedVec<Node>.init(allocator);
            defer {
                for (k of 0..extra.items.len) extra.items[@as(usize, @intCast(k))].deinit(allocator);
                extra.deinit();
            }
            let k: usize = 0;
            while (k < count) {
                try extra.push(try createEmptyCell(allocator, schema, is_hdr));
                k += 1;
            }
            let efrag = try Fragment.fromSlice(allocator, extra.items);
            defer efrag.deinit(allocator);
            try tr.insert(allocator, abs_pos, efrag);
        }
        row += 1;
    }
    return true;
}

/// Set an attribute on all cells in the selected rectangle.
pub fn setCellAttr(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    tr: *Transform,
    from_pos: usize,
    to_pos: usize,
    name: []const u8,
    value: AttrValue,
): !bool {
    const base_step = tr.mapping.maps.items.len;
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    const cells = try trect.map.cellsInRect(allocator, trect.rect());
    defer { unsafe { allocator.free(cells); } }
    for (cpos of cells) {
        const abs_pos = mapSince(tr, base_step, trect.table_start + cpos);
        try tr.setNodeAttribute(allocator, abs_pos, name, value);
    }
    return true;
}

/// Toggle header state for the first row, first column, or selected cells.
pub fn toggleHeader(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    tr: *Transform,
    from_pos: usize,
    to_pos: usize,
    kind: ToggleHeaderType,
): !bool {
    const base_step = tr.mapping.maps.items.len;
    let trect = (try selectedRect(allocator, schema, &tr.doc, from_pos, to_pos)) orelse return false;
    defer trect.deinit(allocator);
    const types = tableNodeTypes(schema);

    switch (kind) {
        .Row => {
            const is_hdr = rowIsHeader(schema, &trect.map, trect.table, 0);
            const target_type = if (is_hdr) types.cell else types.header_cell;
            const row_rect = Rect{ left: 0, top: 0, right: trect.map.width, bottom: 1 };
            const cells = try trect.map.cellsInRect(allocator, row_rect);
            defer { unsafe { allocator.free(cells); } }
            for (cpos of cells) {
                const abs_pos = mapSince(tr, base_step, trect.table_start + cpos);
                try tr.setNodeMarkup(allocator, abs_pos, target_type, null);
            }
            return true;
        }
        .Column => {
            const is_hdr = columnIsHeader(schema, &trect.map, trect.table, 0);
            const target_type = if (is_hdr) types.cell else types.header_cell;
            const col_rect = Rect{ left: 0, top: 0, right: 1, bottom: trect.map.height };
            const cells = try trect.map.cellsInRect(allocator, col_rect);
            defer { unsafe { allocator.free(cells); } }
            for (cpos of cells) {
                const abs_pos = mapSince(tr, base_step, trect.table_start + cpos);
                try tr.setNodeMarkup(allocator, abs_pos, target_type, null);
            }
            return true;
        }
        .Cell => {
            const cells = try trect.map.cellsInRect(allocator, trect.rect());
            defer { unsafe { allocator.free(cells); } }
            for (cpos of cells) {
                const abs_pos = mapSince(tr, base_step, trect.table_start + cpos);
                if (cell := tr.doc.nodeAt(abs_pos)) {
                    const is_hdr = tableRoleOf(schema, cell.type_name) == TableRole.HeaderCell;
                    try tr.setNodeMarkup(allocator, abs_pos, if (is_hdr) types.cell else types.header_cell, null);
                }
            }
            return true;
        }
    }
}

pub fn toggleHeaderRow(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    return try toggleHeader(allocator, schema, tr, from_pos, to_pos, ToggleHeaderType.Row);
}

pub fn toggleHeaderColumn(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    return try toggleHeader(allocator, schema, tr, from_pos, to_pos, ToggleHeaderType.Column);
}

pub fn toggleHeaderCell(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, from_pos: usize, to_pos: usize): !bool {
    return try toggleHeader(allocator, schema, tr, from_pos, to_pos, ToggleHeaderType.Cell);
}

/// Delete the entire table enclosing `pos`.
pub fn deleteTable(allocator: std.mem.Allocator, schema: *const Schema, tr: *Transform, pos: usize): !bool {
    let rp = try ResolvedPos.resolve(allocator, &tr.doc, pos);
    defer rp.deinit(allocator);
    const tbl = findTable(schema, &rp) orelse return false;
    try tr.deleteRange(allocator, tbl.pos, tbl.pos + tbl.node.nodeSize());
    return true;
}

/// Return the next cell position in reading order (`dir > 0` forward, `dir < 0` backward).
pub fn goToNextCell(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, pos: usize, dir: i32): !usize? {
    let rp = try ResolvedPos.resolve(allocator, doc, pos);
    defer rp.deinit(allocator);
    const cpos = findCellPos(schema, &rp) orelse return null;
    let cell_rp = try ResolvedPos.resolve(allocator, doc, cpos);
    defer cell_rp.deinit(allocator);
    if (next_rp := try nextCell(allocator, schema, &cell_rp, Direction.Horiz, dir)) {
        let tmp = next_rp;
        defer tmp.deinit(allocator);
        return tmp.pos;
    }
    return null;
}
