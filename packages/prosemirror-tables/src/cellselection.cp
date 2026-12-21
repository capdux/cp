import { Schema, Node, Fragment, Slice, ResolvedPos } from "../../prosemirror-model/src/index.cp";
import { Mapping, Transform } from "../../prosemirror-transform/src/index.cp";
import { TableError, tableNodeTypes } from "./schema.cp";
import { TableMap, Rect } from "./tablemap.cp";
import { findTable } from "./util.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct CellBookmark {
    pub anchor: usize = 0,
    pub head: usize = 0,

    pub fn map(mapping: *const Mapping): CellBookmark {
        return CellBookmark{
            anchor: mapping.map(_.anchor, 1),
            head: mapping.map(_.head, 1),
        };
    }

    pub fn resolve(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node): !CellSelection {
        return try CellSelection.create(allocator, schema, doc, _.anchor, _.head);
    }
}

pub struct CellSelection {
    pub anchor_cell_pos: usize = 0,
    pub head_cell_pos: usize = 0,
    pub table_start: usize = 0,
    pub rect: Rect = Rect{},
    pub cell_positions: []usize = [],

    pub static fn create(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        doc: *const Node,
        anchor_cell_pos: usize,
        head_cell_pos_opt: usize?,
    ): !CellSelection {
        const head_pos = head_cell_pos_opt orelse anchor_cell_pos;
        let ra = try ResolvedPos.resolve(allocator, doc, anchor_cell_pos);
        defer ra.deinit(allocator);
        const tbl = findTable(schema, &ra) orelse return TableError.NotATable;
        let tmap = try TableMap.compute(allocator, tbl.node);
        defer tmap.deinit(allocator);

        const rect = try tmap.rectBetween(anchor_cell_pos - tbl.start, head_pos - tbl.start);
        const rel_cells = try tmap.cellsInRect(allocator, rect);
        defer { unsafe { allocator.free(rel_cells); } }

        let abs_cells = try unsafe { allocator.alloc(usize, rel_cells.len) };
        for (i of 0..rel_cells.len) {
            const idx = @as(usize, @intCast(i));
            abs_cells[idx] = tbl.start + rel_cells[idx];
        }
        return CellSelection{
            anchor_cell_pos: anchor_cell_pos,
            head_cell_pos: head_pos,
            table_start: tbl.start,
            rect: rect,
            cell_positions: abs_cells,
        };
    }

    pub static fn colSelection(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        doc: *const Node,
        anchor_cell_pos: usize,
        head_cell_pos_opt: usize?,
    ): !CellSelection {
        const head_pos = head_cell_pos_opt orelse anchor_cell_pos;
        let ra = try ResolvedPos.resolve(allocator, doc, anchor_cell_pos);
        defer ra.deinit(allocator);
        const tbl = findTable(schema, &ra) orelse return TableError.NotATable;
        let tmap = try TableMap.compute(allocator, tbl.node);
        defer tmap.deinit(allocator);
        const ra_rect = try tmap.findCell(anchor_cell_pos - tbl.start);
        const rh_rect = try tmap.findCell(head_pos - tbl.start);
        const top_col = ra_rect.left;
        const bot_col = if (rh_rect.right > 0) rh_rect.right - 1 else 0;
        const top_pos = tbl.start + tmap.map[top_col];
        const bot_pos = tbl.start + tmap.map[(tmap.height - 1) * tmap.width + bot_col];
        return try CellSelection.create(allocator, schema, doc, top_pos, bot_pos);
    }

    pub static fn rowSelection(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        doc: *const Node,
        anchor_cell_pos: usize,
        head_cell_pos_opt: usize?,
    ): !CellSelection {
        const head_pos = head_cell_pos_opt orelse anchor_cell_pos;
        let ra = try ResolvedPos.resolve(allocator, doc, anchor_cell_pos);
        defer ra.deinit(allocator);
        const tbl = findTable(schema, &ra) orelse return TableError.NotATable;
        let tmap = try TableMap.compute(allocator, tbl.node);
        defer tmap.deinit(allocator);
        const ra_rect = try tmap.findCell(anchor_cell_pos - tbl.start);
        const rh_rect = try tmap.findCell(head_pos - tbl.start);
        const left_pos = tbl.start + tmap.map[ra_rect.top * tmap.width];
        const right_row = if (rh_rect.bottom > 0) rh_rect.bottom - 1 else 0;
        const right_pos = tbl.start + tmap.map[right_row * tmap.width + (tmap.width - 1)];
        return try CellSelection.create(allocator, schema, doc, left_pos, right_pos);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cell_positions.len > 0) unsafe { allocator.free(_.cell_positions); }
        _.cell_positions = [];
    }

    pub fn isColSelection(tmap: *const TableMap): bool {
        return _.rect.top == 0 && _.rect.bottom == tmap.height;
    }

    pub fn isRowSelection(tmap: *const TableMap): bool {
        return _.rect.left == 0 && _.rect.right == tmap.width;
    }

    pub fn eq(other: CellSelection): bool {
        return _.anchor_cell_pos == other.anchor_cell_pos && _.head_cell_pos == other.head_cell_pos;
    }

    pub fn getBookmark(): CellBookmark {
        return CellBookmark{ anchor: _.anchor_cell_pos, head: _.head_cell_pos };
    }

    pub fn map(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, mapping: *const Mapping): !CellSelection {
        const next_anchor = mapping.map(_.anchor_cell_pos, 1);
        const next_head = mapping.map(_.head_cell_pos, 1);
        return try CellSelection.create(allocator, schema, doc, next_anchor, next_head);
    }

    pub fn content(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node): !Slice {
        const types = tableNodeTypes(schema);
        let rows = ManagedVec<Node>.init(allocator);
        defer {
            for (i of 0..rows.items.len) rows.items[@as(usize, @intCast(i))].deinit(allocator);
            rows.deinit();
        }
        let ra = try ResolvedPos.resolve(allocator, doc, _.anchor_cell_pos);
        defer ra.deinit(allocator);
        const tbl = findTable(schema, &ra) orelse return Slice.empty();
        let tmap = try TableMap.compute(allocator, tbl.node);
        defer tmap.deinit(allocator);

        let r = _.rect.top;
        while (r < _.rect.bottom) {
            let cells = ManagedVec<Node>.init(allocator);
            defer {
                for (i of 0..cells.items.len) cells.items[@as(usize, @intCast(i))].deinit(allocator);
                cells.deinit();
            }
            let c = _.rect.left;
            while (c < _.rect.right) {
                const rel_pos = tmap.map[r * tmap.width + c];
                if (cell := tbl.node.nodeAt(rel_pos)) {
                    try cells.push(try cell.clone(allocator));
                }
                c += 1;
            }
            let rfrag = try Fragment.fromSlice(allocator, cells.items);
            defer rfrag.deinit(allocator);
            try rows.push(try Node.create(allocator, schema, types.row, null, rfrag, null));
            r += 1;
        }
        let tfrag = try Fragment.fromSlice(allocator, rows.items);
        defer tfrag.deinit(allocator);
        let sub_table = try Node.create(allocator, schema, types.table, null, tfrag, null);
        defer sub_table.deinit(allocator);
        const tarr: [1]Node = [sub_table];
        let out_frag = try Fragment.fromSlice(allocator, &tarr);
        defer out_frag.deinit(allocator);
        return try Slice.init(allocator, out_frag, 1, 1);
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "{{\"type\":\"cell\",\"anchor\":{d},\"head\":{d}}}",
            .{ _.anchor_cell_pos, _.head_cell_pos },
        );
    }
}
