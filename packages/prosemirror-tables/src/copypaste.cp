import { Schema, Node, Fragment, Slice, AttrValue } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import { TableRole, tableRoleOf, tableNodeTypes, createEmptyCell } from "./schema.cp";
import { TableMap, Rect } from "./tablemap.cp";
import { addColumn, addRow } from "./commands.cp";
import { TableRect , mapSince } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct Area {
    pub width: usize = 0,
    pub height: usize = 0,
    pub rows: []Fragment = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.rows.len) {
            _.rows[@as(usize, @intCast(i))].deinit(allocator);
        }
        if (_.rows.len > 0) unsafe { allocator.free(_.rows); }
        _.rows = [];
        _.width = 0;
        _.height = 0;
    }
}

/// Extract a rectangular grid of table rows from a pasted `Slice`, if it represents table cells.
pub fn pastedCells(allocator: std.mem.Allocator, schema: *const Schema, slice: Slice): !Area? {
    if (slice.size() == 0) return null;
    let frag = slice.content;
    // Unwrap outer table if present
    if (frag.childCount() == 1) {
        if (first := frag.firstChild()) {
            if (tableRoleOf(schema, first.type_name) == TableRole.Table) {
                frag = first.content;
            }
        }
    }
    if (frag.childCount() == 0) return null;
    const first_role = tableRoleOf(schema, frag.firstChild().?.type_name);
    if (first_role != TableRole.Row && first_role != TableRole.Cell && first_role != TableRole.HeaderCell) {
        return null;
    }

    let rows = std.ArrayList(Fragment).empty;
    errdefer {
        for (i of 0..rows.items.len) rows.items[@as(usize, @intCast(i))].deinit(allocator);
        rows.deinit(allocator);
    }
    let max_width: usize = 0;

    if (first_role == TableRole.Row) {
        for (row_node of frag.content) {
            if (tableRoleOf(schema, row_node.type_name) != TableRole.Row) continue;
            if (row_node.childCount() > max_width) max_width = row_node.childCount();
            try rows.append(allocator, try row_node.content.clone(allocator));
        }
    } else {
        max_width = frag.childCount();
        try rows.append(allocator, try frag.clone(allocator));
    }

    if (rows.items.len == 0 || max_width == 0) {
        for (i of 0..rows.items.len) rows.items[@as(usize, @intCast(i))].deinit(allocator);
        rows.deinit(allocator);
        return null;
    }

    return Area{
        width: max_width,
        height: rows.items.len,
        rows: try rows.toOwnedSlice(allocator),
    };
}

/// Clip or repeat `area` to match `target_width x target_height`.
pub fn clipCells(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    area: *const Area,
    target_width: usize,
    target_height: usize,
): !Area {
    let out_rows = try unsafe { allocator.alloc(Fragment, target_height) };
    let built: usize = 0;
    errdefer {
        for (i of 0..built) out_rows[@as(usize, @intCast(i))].deinit(allocator);
        unsafe { allocator.free(out_rows); }
    }

    let r: usize = 0;
    while (r < target_height) {
        const src_row = area.rows[r % area.height];
        let cells = ManagedVec<Node>.init(allocator);
        defer {
            for (i of 0..cells.items.len) cells.items[@as(usize, @intCast(i))].deinit(allocator);
            cells.deinit();
        }
        let c: usize = 0;
        while (c < target_width) {
            if (c < src_row.childCount()) {
                try cells.push(try src_row.content[c].clone(allocator));
            } else {
                try cells.push(try createEmptyCell(allocator, schema, false));
            }
            c += 1;
        }
        out_rows[r] = try Fragment.fromSlice(allocator, cells.items);
        built += 1;
        r += 1;
    }
    return Area{
        width: target_width,
        height: target_height,
        rows: out_rows,
    };
}

/// Insert `area` into a table starting at `rect.left, rect.top`.
pub fn insertCells(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    tr: *Transform,
    table_start: usize,
    rect: Rect,
    area: *const Area,
): !void {
    const base_step = tr.mapping.maps.items.len;
    const tbl_pos = if (table_start > 0) table_start - 1 else 0;
    const tbl = tr.doc.nodeAt(tbl_pos) orelse return;
    let map = try TableMap.compute(allocator, tbl);
    defer map.deinit(allocator);

    let r: usize = 0;
    while (r < area.height && rect.top + r < map.height) {
        const src_row = area.rows[r];
        let c: usize = 0;
        while (c < area.width && rect.left + c < map.width && c < src_row.childCount()) {
            const rel_cell = map.map[(rect.top + r) * map.width + (rect.left + c)];
            const abs_cell = mapSince(tr, base_step, table_start + rel_cell);
            if (old_cell := tr.doc.nodeAt(abs_cell)) {
                const new_cell = src_row.content[c];
                const arr: [1]Node = [new_cell];
                let frag = try Fragment.fromSlice(allocator, &arr);
                defer frag.deinit(allocator);
                try tr.replaceWith(allocator, abs_cell, abs_cell + old_cell.nodeSize(), frag);
            }
            c += 1;
        }
        r += 1;
    }
    * = schema;
}

pub struct ColumnResizingOptions {
    pub handle_width: usize = 5,
    pub cell_min_width: usize = 25,
    pub default_cell_min_width: usize = 100,
    pub last_column_resizable: bool = true,
}

pub struct Dragging {
    pub start_x: i32 = 0,
    pub start_width: usize = 0,
}

pub struct ResizeState {
    pub active_handle: i32 = -1,
    pub dragging: Dragging? = null,

    pub static fn initial(): ResizeState {
        return ResizeState{ active_handle: -1, dragging: null };
    }

    pub fn isDragging(): bool {
        return _.dragging != null;
    }
}

pub struct TableEditingOptions {
    pub allow_table_node_selection: bool = false,
}

/// Compute column widths in pixels for a table, falling back to `default_min_width`.
pub fn computeColumnWidths(
    allocator: std.mem.Allocator,
    table: *const Node,
    default_min_width: usize,
): ![]usize {
    let map = try TableMap.compute(allocator, table);
    defer map.deinit(allocator);
    let widths = try unsafe { allocator.alloc(usize, map.width) };
    for (i of 0..map.width) widths[@as(usize, @intCast(i))] = default_min_width;

    if (map.height > 0) {
        let col: usize = 0;
        while (col < map.width) {
            const rel = map.map[col];
            if (cell := table.nodeAt(rel)) {
                const cw = cell.attrs.getInt("colwidth", 0);
                if (cw > 0) widths[col] = @as(usize, @intCast(cw));
            }
            col += 1;
        }
    }
    return widths;
}
