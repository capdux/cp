import { Schema, Node, Fragment, Slice, DomNode, DOMSerializer, ResolvedPos } from "../../prosemirror-model/src/index.cp";
import { Transform } from "../../prosemirror-transform/src/index.cp";
import { TableRole, tableRoleOf, createEmptyCell } from "./schema.cp";
import { TableMap, Rect } from "./tablemap.cp";
import { CellSelection } from "./cellselection.cp";
import { Area, pastedCells, clipCells, insertCells, computeColumnWidths } from "./copypaste.cp";
import { findTable, findCellPos , mapSince } from "./util.cp";
const std = @import("std");

pub struct ColWidths {
    pub widths: []usize = [],
    pub total_width: usize = 0,
    pub fixed_width: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.widths.len > 0) unsafe { allocator.free(_.widths); }
        _.widths = [];
        _.total_width = 0;
    }
}

pub struct TableView {
    pub default_cell_min_width: usize = 100,
    pub col_widths: ColWidths = ColWidths{},

    pub static fn init(allocator: std.mem.Allocator, table: *const Node, default_cell_min_width: usize): !TableView {
        const cw = try updateColumnsOnResize(allocator, table, default_cell_min_width, null, 0);
        return TableView{
            default_cell_min_width: default_cell_min_width,
            col_widths: cw,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.col_widths.deinit(allocator);
    }

    pub fn update(*_, allocator: std.mem.Allocator, table: *const Node): !bool {
        if (!std.mem.eql(u8, table.type_name, "table")) return false;
        _.col_widths.deinit(allocator);
        _.col_widths = try updateColumnsOnResize(allocator, table, _.default_cell_min_width, null, 0);
        return true;
    }

    /// Render a `<colgroup>` DOM node reflecting the current computed column widths.
    pub fn renderColGroup(allocator: std.mem.Allocator): !DomNode {
        let cg = try DomNode.createElement(allocator, "colgroup");
        errdefer cg.deinit(allocator);
        for (w of _.col_widths.widths) {
            let col = try DomNode.createElement(allocator, "col");
            errdefer col.deinit(allocator);
            const style = try std.fmt.allocPrint(allocator, "width: {d}px", .{w});
            defer { unsafe { allocator.free(style); } }
            try col.setAttr(allocator, "style", style);
            try cg.appendChild(allocator, col);
        }
        return cg;
    }

    /// Render the full table with `<colgroup>` and table style width as an HTML string.
    pub fn renderTableHtml(allocator: std.mem.Allocator, schema: *const Schema, table: *const Node): ![]u8 {
        const ser = DOMSerializer.fromSchema(schema);
        let dom = try ser.serializeNode(allocator, table.*);
        defer dom.deinit(allocator);
        const style = try std.fmt.allocPrint(allocator, "width: {d}px", .{_.col_widths.total_width});
        defer { unsafe { allocator.free(style); } }
        try dom.setAttr(allocator, "style", style);
        return try dom.toHtml(allocator);
    }
}

/// Recompute column widths for a table, optionally overriding one column during a drag resize.
pub fn updateColumnsOnResize(
    allocator: std.mem.Allocator,
    table: *const Node,
    cell_min_width: usize,
    override_col: usize?,
    override_value: usize,
): !ColWidths {
    let widths = try computeColumnWidths(allocator, table, cell_min_width);
    errdefer { unsafe { allocator.free(widths); } }

    let fixed = true;
    let total: usize = 0;
    for (i of 0..widths.len) {
        const idx = @as(usize, @intCast(i));
        if (oc := override_col) {
            if (idx == oc) {
                widths[idx] = if (override_value < cell_min_width) cell_min_width else override_value;
            }
        }
        if (widths[idx] == 0) {
            fixed = false;
            widths[idx] = cell_min_width;
        }
        total += widths[idx];
    }
    return ColWidths{
        widths: widths,
        total_width: total,
        fixed_width: fixed,
    };
}

/// Clear the contents of all cells in a CellSelection, leaving each cell with a single empty paragraph.
pub fn deleteCellSelection(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    tr: *Transform,
    sel: *const CellSelection,
): !bool {
    const base_step = tr.mapping.maps.items.len;
    if (sel.cell_positions.len == 0) return false;
    let i = sel.cell_positions.len;
    while (i > 0) {
        i -= 1;
        const abs_pos = mapSince(tr, base_step, sel.cell_positions[i]);
        if (cell := tr.doc.nodeAt(abs_pos)) {
            const is_hdr = tableRoleOf(schema, cell.type_name) == TableRole.HeaderCell;
            let empty_cell = try createEmptyCell(allocator, schema, is_hdr);
            defer empty_cell.deinit(allocator);
            // Preserve cell attrs (colspan/rowspan)
            let cleared = try Node.create(allocator, schema, cell.type_name, cell.attrs, empty_cell.content, cell.marks);
            defer cleared.deinit(allocator);
            const arr: [1]Node = [cleared];
            let frag = try Fragment.fromSlice(allocator, &arr);
            defer frag.deinit(allocator);
            try tr.replaceWith(allocator, abs_pos, abs_pos + cell.nodeSize(), frag);
        }
    }
    return true;
}

/// Handle pasting a `Slice` into a table at `pos`. If the slice contains table cells,
/// paste them as a rectangular grid starting at the cell containing `pos`.
pub fn handlePaste(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    tr: *Transform,
    pos: usize,
    slice: Slice,
): !bool {
    let area = (try pastedCells(allocator, schema, slice)) orelse return false;
    defer area.deinit(allocator);

    let rp = try ResolvedPos.resolve(allocator, &tr.doc, pos);
    defer rp.deinit(allocator);
    const tbl = findTable(schema, &rp) orelse return false;
    const cpos = findCellPos(schema, &rp) orelse return false;
    let map = try TableMap.compute(allocator, tbl.node);
    defer map.deinit(allocator);
    const cell_rect = map.findCell(cpos - tbl.start) catch return false;

    let clipped = try clipCells(allocator, schema, &area, area.width, area.height);
    defer clipped.deinit(allocator);
    try insertCells(allocator, schema, tr, tbl.start, cell_rect, &clipped);
    return true;
}

/// Parse a `CellSelection` from its JSON representation `{"type":"cell","anchor":A,"head":H}`.
pub fn cellSelectionFromJson(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    doc: *const Node,
    json: []const u8,
): !CellSelection? {
    const a_idx = std.mem.indexOf(u8, json, "\"anchor\":") orelse return null;
    const h_idx = std.mem.indexOf(u8, json, "\"head\":") orelse return null;
    const anchor = parseNumAfter(json, a_idx + 9) orelse return null;
    const head = parseNumAfter(json, h_idx + 7) orelse return null;
    return try CellSelection.create(allocator, schema, doc, anchor, head);
}

fn parseNumAfter(s: []const u8, start_pos: usize): usize? {
    let i = start_pos;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t')) i += 1;
    const begin = i;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') i += 1;
    if (i == begin) return null;
    return std.fmt.parseInt(usize, s[begin..i], 10) catch null;
}

/// Plugin key constants matching upstream prosemirror-tables.
pub const tableEditingKey: []const u8 = "selectingCells$";
pub const fixTablesKey: []const u8 = "fix-tables$";
pub const columnResizingPluginKey: []const u8 = "tableColumnResizing$";
