// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// GFM table structure extraction, alignment detection, and pipe-escaped rendering.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    DomTree,
    NodeKind,
    NO_NODE,
    strEq,
    eqIgnoreCase,
    trimHtmlSpaces,
} from "./dom.cp";
import { isHiddenNode } from "./visibility.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TableAlign: u8 {
    Default = 0,
    Left = 1,
    Center = 2,
    Right = 3,
}

pub struct TableRowNodes {
    pub cells: ManagedVec<u32>,
    pub is_header: bool,
}

pub struct TableSpec {
    alloc: std.mem.Allocator;
    pub captions: ManagedVec<u32>;
    pub rows: ManagedVec<TableRowNodes>;
    pub aligns: ManagedVec<TableAlign>;
    pub has_header: bool;

    pub static fn init(alloc: std.mem.Allocator): TableSpec {
        return TableSpec{
            alloc: alloc,
            captions: ManagedVec<u32>.init(alloc),
            rows: ManagedVec<TableRowNodes>.init(alloc),
            aligns: ManagedVec<TableAlign>.init(alloc),
            has_header: false,
        };
    }

    pub fn deinit(*_) {
        _.captions.deinit();
        let i: usize = 0;
        while (i < _.rows.items.len) : (i += 1) {
            _.rows.items[i].cells.deinit();
        }
        _.rows.deinit();
        _.aligns.deinit();
    }
}

pub fn isPresentationalTable(tree: DomTree, node_id: u32): bool {
    if (role := tree.getAttr(node_id, "role")) {
        const r = trimHtmlSpaces(role);
        if (eqIgnoreCase(r, "presentation") || eqIgnoreCase(r, "none")) {
            return true;
        }
    }
    return false;
}

fn parseAlignStr(val: string): TableAlign {
    const t = trimHtmlSpaces(val);
    if (eqIgnoreCase(t, "left")) return TableAlign.Left;
    if (eqIgnoreCase(t, "center")) return TableAlign.Center;
    if (eqIgnoreCase(t, "right")) return TableAlign.Right;
    return TableAlign.Default;
}

fn detectCellAlign(tree: DomTree, cell_id: u32): TableAlign {
    if (a := tree.getAttr(cell_id, "align")) {
        const parsed = parseAlignStr(a);
        if (parsed != TableAlign.Default) return parsed;
    }
    if (style := tree.getAttr(cell_id, "style")) {
        let i: usize = 0;
        while (i < style.len) {
            let semi = i;
            while (semi < style.len && style[semi] != ';') : (semi += 1) {}
            const decl = style[i..semi];
            i = if (semi < style.len) semi + 1 else style.len;

            let colon: usize = 0;
            let found = false;
            while (colon < decl.len) : (colon += 1) {
                if (decl[colon] == ':') {
                    found = true;
                    break;
                }
            }
            if (!found) continue;
            const prop = trimHtmlSpaces(decl[0..colon]);
            if (eqIgnoreCase(prop, "text-align")) {
                const parsed = parseAlignStr(decl[colon + 1 .. decl.len]);
                if (parsed != TableAlign.Default) return parsed;
            }
        }
    }
    return TableAlign.Default;
}

fn collectRow(
    alloc: std.mem.Allocator,
    tree: DomTree,
    tr_id: u32,
    in_thead: bool,
    in_tfoot: bool,
    spec: *TableSpec,
): void ! std.mem.Allocator.Error {
    if (isHiddenNode(tree, tr_id)) return;

    let row_cells = ManagedVec<u32>.init(alloc);
    errdefer row_cells.deinit();

    let all_th = true;
    let child = tree.nodes.items[tr_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "th") || strEq(cn.tag, "td")) {
                if (!strEq(cn.tag, "th")) {
                    all_th = false;
                }
                const col_idx = row_cells.items.len;
                row_cells.push(child) catch return error.OutOfMemory;

                const al = detectCellAlign(tree, child);
                if (col_idx >= spec.aligns.items.len) {
                    spec.aligns.push(al) catch return error.OutOfMemory;
                } else if (spec.aligns.items[col_idx] == TableAlign.Default && al != TableAlign.Default) {
                    spec.aligns.items[col_idx] = al;
                }
            }
        }
        child = cn.next_sibling;
    }

    if (row_cells.items.len == 0) {
        row_cells.deinit();
        return;
    }

    const is_first_row = spec.rows.items.len == 0;
    const is_hdr = is_first_row && (in_thead || (!in_tfoot && all_th));
    if (is_hdr) {
        spec.has_header = true;
    }

    spec.rows.push(TableRowNodes{
        cells: row_cells,
        is_header: is_hdr,
    }) catch return error.OutOfMemory;
}

/// Inspects a `<table>` element and extracts captions, rows, cells, and column alignments.
pub fn extractTableSpec(
    alloc: std.mem.Allocator,
    tree: DomTree,
    table_id: u32,
): TableSpec ! std.mem.Allocator.Error {
    let spec = TableSpec.init(alloc);
    errdefer spec.deinit();

    let child = tree.nodes.items[table_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "caption")) {
                spec.captions.push(child) catch return error.OutOfMemory;
            } else if (strEq(cn.tag, "tr")) {
                collectRow(alloc, tree, child, false, false, *spec)?;
            } else if (strEq(cn.tag, "thead") || strEq(cn.tag, "tbody") || strEq(cn.tag, "tfoot")) {
                const in_thead = strEq(cn.tag, "thead");
                const in_tfoot = strEq(cn.tag, "tfoot");
                let sec_child = cn.first_child;
                while (sec_child != NO_NODE) {
                    const scn = tree.nodes.items[sec_child as usize];
                    if (scn.kind == NodeKind.Element && strEq(scn.tag, "tr")) {
                        collectRow(alloc, tree, sec_child, in_thead, in_tfoot, *spec)?;
                    }
                    sec_child = scn.next_sibling;
                }
            }
        }
        child = cn.next_sibling;
    }

    return spec;
}

/// Escapes pipes and flattens newlines to `<br>` for a GFM table cell.
pub fn sanitizeCellText(
    alloc: std.mem.Allocator,
    raw: string,
): ([]u8) ! std.mem.Allocator.Error {
    const trimmed = trimHtmlSpaces(raw);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c == '|') {
            out.appendSlice("\\|") catch return error.OutOfMemory;
            i += 1;
        } else if (c == '\r' || c == '\n') {
            // Collapse consecutive newlines into a single <br>
            while (i < trimmed.len && (trimmed[i] == '\r' || trimmed[i] == '\n' || trimmed[i] == ' ' || trimmed[i] == '\t')) : (i += 1) {}
            if (i < trimmed.len) {
                out.appendSlice("<br>") catch return error.OutOfMemory;
            }
        } else {
            out.appendByte(c) catch return error.OutOfMemory;
            i += 1;
        }
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn alignSeparator(al: TableAlign): string {
    switch (al) {
        .Left => return ":---",
        .Center => return ":---:",
        .Right => return "---:",
        .Default => return "---",
    }
}

/// Renders pre-converted cell text rows into a GFM pipe table.
pub fn renderGfmTable(
    alloc: std.mem.Allocator,
    rendered_rows: []const []const []u8,
    aligns: []const TableAlign,
    has_header: bool,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    * = alloc;
    if (rendered_rows.len == 0) return;

    let max_cols: usize = 0;
    let r: usize = 0;
    while (r < rendered_rows.len) : (r += 1) {
        if (rendered_rows[r].len > max_cols) {
            max_cols = rendered_rows[r].len;
        }
    }
    if (max_cols == 0) return;

    // Header row (either first row or synthetic empty header)
    out.appendByte('|') catch return error.OutOfMemory;
    let c: usize = 0;
    while (c < max_cols) : (c += 1) {
        out.appendByte(' ') catch return error.OutOfMemory;
        if (has_header && c < rendered_rows[0].len) {
            out.appendSlice(rendered_rows[0][c]) catch return error.OutOfMemory;
        }
        out.appendSlice(" |") catch return error.OutOfMemory;
    }
    out.appendByte('\n') catch return error.OutOfMemory;

    // Alignment separator row
    out.appendByte('|') catch return error.OutOfMemory;
    c = 0;
    while (c < max_cols) : (c += 1) {
        const al = if (c < aligns.len) aligns[c] else TableAlign.Default;
        out.appendByte(' ') catch return error.OutOfMemory;
        out.appendSlice(alignSeparator(al)) catch return error.OutOfMemory;
        out.appendSlice(" |") catch return error.OutOfMemory;
    }

    // Data rows
    const start_row: usize = if (has_header) 1 else 0;
    r = start_row;
    while (r < rendered_rows.len) : (r += 1) {
        out.appendByte('\n') catch return error.OutOfMemory;
        out.appendByte('|') catch return error.OutOfMemory;
        c = 0;
        while (c < max_cols) : (c += 1) {
            out.appendByte(' ') catch return error.OutOfMemory;
            if (c < rendered_rows[r].len) {
                out.appendSlice(rendered_rows[r][c]) catch return error.OutOfMemory;
            }
            out.appendSlice(" |") catch return error.OutOfMemory;
        }
    }
}
