import { Schema, Node, ResolvedPos } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import { TableRole, tableRoleOf, isCellRole } from "./schema.cp";
import { TableMap, Rect, Direction } from "./tablemap.cp";
const std = @import("std");

/// Map `pos` (in the document at `start_step`) forward through steps added to `tr` since `start_step`.
pub fn mapSince(tr: *const Transform, start_step: usize, pos: usize): usize {
    let cur = pos;
    let i = start_step;
    while (i < tr.mapping.maps.items.len) {
        cur = tr.mapping.maps.items[i].map(cur, 1);
        i += 1;
    }
    return cur;
}

pub struct FindNodeResult {
    pub node: *const Node,
    pub pos: usize = 0,
    pub start: usize = 0,
    pub depth: usize = 0,
}

pub struct TableRect {
    pub left: usize = 0,
    pub top: usize = 0,
    pub right: usize = 0,
    pub bottom: usize = 0,
    pub table_start: usize = 0,
    pub table: *const Node,
    pub map: TableMap,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.map.deinit(allocator);
    }

    pub fn rect(): Rect {
        return Rect{ left: _.left, top: _.top, right: _.right, bottom: _.bottom };
    }
}

pub fn cellAround(allocator: std.mem.Allocator, schema: *const Schema, rp: *const ResolvedPos): !ResolvedPos? {
    let d = rp.depth;
    while (d > 0) {
        const n = rp.node(@as(i32, @intCast(d)));
        if (tableRoleOf(schema, n.type_name) == TableRole.Row) {
            const p = try rp.before(@as(i32, @intCast(d + 1)));
            return try ResolvedPos.resolve(allocator, rp.doc(), p);
        }
        d -= 1;
    }
    return null;
}

pub fn findCellPos(schema: *const Schema, rp: *const ResolvedPos): usize? {
    let d = rp.depth;
    while (d > 0) {
        const n = rp.node(@as(i32, @intCast(d)));
        if (isCellRole(tableRoleOf(schema, n.type_name))) {
            return rp.before(@as(i32, @intCast(d))) catch null;
        }
        d -= 1;
    }
    return null;
}

pub fn findTable(schema: *const Schema, rp: *const ResolvedPos): FindNodeResult? {
    let d = rp.depth;
    while (d > 0) {
        const n = rp.node(@as(i32, @intCast(d)));
        if (tableRoleOf(schema, n.type_name) == TableRole.Table) {
            const pos = rp.before(@as(i32, @intCast(d))) catch return null;
            return FindNodeResult{
                node: n,
                pos: pos,
                start: pos + 1,
                depth: d,
            };
        }
        d -= 1;
    }
    return null;
}

pub fn isInTable(schema: *const Schema, rp: *const ResolvedPos): bool {
    return findTable(schema, rp) != null;
}

pub fn pointsAtCell(schema: *const Schema, rp: *const ResolvedPos): bool {
    if (tableRoleOf(schema, rp.parent().type_name) != TableRole.Row) return false;
    return rp.nodeAfter() != null;
}

pub fn moveCellForward(allocator: std.mem.Allocator, rp: *const ResolvedPos): !ResolvedPos {
    const after = rp.nodeAfter() orelse return try rp.clone(allocator);
    return try ResolvedPos.resolve(allocator, rp.doc(), rp.pos + after.nodeSize());
}

pub fn inSameTable(schema: *const Schema, a: *const ResolvedPos, b: *const ResolvedPos): bool {
    const ta = findTable(schema, a) orelse return false;
    const tb = findTable(schema, b) orelse return false;
    return ta.pos == tb.pos;
}

pub fn cellNear(allocator: std.mem.Allocator, schema: *const Schema, rp: *const ResolvedPos): !ResolvedPos? {
    if (pointsAtCell(schema, rp)) return try rp.clone(allocator);
    if (around := try cellAround(allocator, schema, rp)) return around;
    let after = rp.nodeAfter();
    let pos = rp.pos;
    while (after != null) {
        if (isCellRole(tableRoleOf(schema, after.?.type_name))) {
            return try ResolvedPos.resolve(allocator, rp.doc(), pos);
        }
        pos += 1;
        after = after.?.firstChild();
    }
    return null;
}

pub fn findCell(allocator: std.mem.Allocator, schema: *const Schema, cell_rp: *const ResolvedPos): !Rect? {
    const tbl = findTable(schema, cell_rp) orelse return null;
    let map = try TableMap.compute(allocator, tbl.node);
    defer map.deinit(allocator);
    const rel = cell_rp.pos - tbl.start;
    return map.findCell(rel) catch null;
}

pub fn nextCell(allocator: std.mem.Allocator, schema: *const Schema, cell_rp: *const ResolvedPos, axis: Direction, dir: i32): !ResolvedPos? {
    const tbl = findTable(schema, cell_rp) orelse return null;
    let map = try TableMap.compute(allocator, tbl.node);
    defer map.deinit(allocator);
    const rel = cell_rp.pos - tbl.start;
    const next_rel = map.nextCell(rel, axis, dir) orelse return null;
    return try ResolvedPos.resolve(allocator, cell_rp.doc(), tbl.start + next_rel);
}

pub fn selectedRect(allocator: std.mem.Allocator, schema: *const Schema, doc: *const Node, from_pos: usize, to_pos: usize): !TableRect? {
    let rf = try ResolvedPos.resolve(allocator, doc, from_pos);
    defer rf.deinit(allocator);
    let rt = try ResolvedPos.resolve(allocator, doc, to_pos);
    defer rt.deinit(allocator);

    const tbl = findTable(schema, &rf) orelse return null;
    const c_from = findCellPos(schema, &rf) orelse return null;
    const c_to = findCellPos(schema, &rt) orelse c_from;

    let map = try TableMap.compute(allocator, tbl.node);
    errdefer map.deinit(allocator);
    const rect = map.rectBetween(c_from - tbl.start, c_to - tbl.start) catch {
        map.deinit(allocator);
        return null;
    };
    return TableRect{
        left: rect.left,
        top: rect.top,
        right: rect.right,
        bottom: rect.bottom,
        table_start: tbl.start,
        table: tbl.node,
        map: map,
    };
}

pub fn rowIsHeader(schema: *const Schema, map: *const TableMap, table: *const Node, row: usize): bool {
    if (row >= map.height) return false;
    let col: usize = 0;
    while (col < map.width) {
        const cell_pos = map.map[row * map.width + col];
        const cell = table.nodeAt(cell_pos) orelse return false;
        if (tableRoleOf(schema, cell.type_name) != TableRole.HeaderCell) return false;
        col += 1;
    }
    return map.width > 0;
}

pub fn columnIsHeader(schema: *const Schema, map: *const TableMap, table: *const Node, col: usize): bool {
    if (col >= map.width) return false;
    let row: usize = 0;
    while (row < map.height) {
        const cell_pos = map.map[row * map.width + col];
        const cell = table.nodeAt(cell_pos) orelse return false;
        if (tableRoleOf(schema, cell.type_name) != TableRole.HeaderCell) return false;
        row += 1;
    }
    return map.height > 0;
}
