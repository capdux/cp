import { mapSince } from "./util.cp";
import { Schema, Node, Fragment, AttrValue } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import { TableRole, tableRoleOf, createEmptyCell, cellRowspan, cellColspan } from "./schema.cp";
import { TableMap, ProblemKind } from "./tablemap.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

/// Repair a single table at `table_pos` in `doc`, appending repair steps to `tr`.
/// Returns true if any repairs were applied.
pub fn fixTable(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    table: *const Node,
    table_pos: usize,
    tr: *Transform,
): !bool {
    const base_step = tr.mapping.maps.items.len;
    let map = try TableMap.compute(allocator, table);
    defer map.deinit(allocator);
    if (!map.hasProblems()) return false;

    let changed = false;
    const table_start = table_pos + 1;

    // 1. Fix overlong rowspans first
    for (prob of map.problems.items) {
        if (prob.kind == ProblemKind.OverlongRowspan) {
            const abs_pos = mapSince(tr, base_step, table_start + prob.pos);
            if (cell := tr.doc.nodeAt(abs_pos)) {
                const cur_rs = cellRowspan(cell);
                const fixed_rs = if (cur_rs > prob.n) cur_rs - prob.n else @as(usize, 1);
                try tr.setNodeAttribute(allocator, abs_pos, "rowspan", AttrValue.initInt(@as(i64, @intCast(fixed_rs))));
                changed = true;
            }
        }
    }

    // 2. Fix missing cells by appending empty cells to short rows
    for (prob of map.problems.items) {
        if (prob.kind == ProblemKind.Missing) {
            // Compute end of row `prob.row` in current doc
            const cur_table_pos = mapSince(tr, base_step, table_pos);
            const cur_table = tr.doc.nodeAt(cur_table_pos) orelse continue;
            let row_end = cur_table_pos + 1;
            let r: usize = 0;
            while (r <= prob.row && r < cur_table.childCount()) {
                const rn = cur_table.maybeChild(r).?;
                if (r == prob.row) {
                    row_end += rn.nodeSize() - 1;
                    break;
                }
                row_end += rn.nodeSize();
                r += 1;
            }
            let cells = ManagedVec<Node>.init(allocator);
            defer {
                for (i of 0..cells.items.len) cells.items[@as(usize, @intCast(i))].deinit(allocator);
                cells.deinit();
            }
            let k: usize = 0;
            while (k < prob.n) {
                try cells.push(try createEmptyCell(allocator, schema, false));
                k += 1;
            }
            let frag = try Fragment.fromSlice(allocator, cells.items);
            defer frag.deinit(allocator);
            try tr.insert(allocator, row_end, frag);
            changed = true;
        }
    }

    // 3. Fix collisions by reducing colspan on colliding cells
    for (prob of map.problems.items) {
        if (prob.kind == ProblemKind.Collision) {
            const abs_pos = mapSince(tr, base_step, table_start + prob.pos);
            if (cell := tr.doc.nodeAt(abs_pos)) {
                const cur_cs = cellColspan(cell);
                if (cur_cs > 1) {
                    const next_cs = if (cur_cs > prob.n) cur_cs - prob.n else @as(usize, 1);
                    try tr.setNodeAttribute(allocator, abs_pos, "colspan", AttrValue.initInt(@as(i64, @intCast(next_cs))));
                    changed = true;
                }
            }
        }
    }

    return changed;
}

/// Scan the entire document and repair all malformed tables, returning a Transform if any fixes were made.
pub fn fixTables(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node): !Transform? {
    let tr = try Transform.init(allocator, schema, doc.*);
    errdefer tr.deinit(allocator);
    let any_fixed = false;

    let pos: usize = 0;
    for (i of 0..doc.childCount()) {
        const idx = @as(usize, @intCast(i));
        const ch = doc.maybeChild(idx).?;
        if (tableRoleOf(schema, ch.type_name) == TableRole.Table) {
            if (try fixTable(allocator, schema, ch, pos, &tr)) {
                any_fixed = true;
            }
        }
        pos += ch.nodeSize();
    }

    if (!any_fixed) {
        tr.deinit(allocator);
        return null;
    }
    return tr;
}
