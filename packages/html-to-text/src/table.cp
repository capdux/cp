// Table layout engine: colspan/rowspan placement, column width/row height offsets, and ASCII rendering
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { HtmlToTextError } from "./options.cp";

pub struct TableCellData {
    pub text: []u8,
    pub colspan: usize = 1,
    pub rowspan: usize = 1,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }
}

pub struct TableRowData {
    pub cells: std.ArrayListUnmanaged(TableCellData) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.cells.items.len) {
            _.cells.items[i].deinit(alloc);
        }
        _.cells.deinit(alloc);
    }
}

struct PlacedCell {
    lines: std.ArrayListUnmanaged([]const u8) = .empty,
    colspan: usize = 1,
    rowspan: usize = 1,
    base_row: usize = 0,
    base_col: usize = 0,
    max_line_len: usize = 0,
}

fn findFirstVacant(occupied: *const std.ArrayListUnmanaged(std.ArrayListUnmanaged(bool)), row: usize, start_col: usize): usize {
    if (row >= occupied.items.len) return start_col;
    let col = start_col;
    while (col < occupied.items[row].items.len && occupied.items[row].items[col]) {
        col += 1;
    }
    return col;
}

fn markOccupied(
    alloc: std.mem.Allocator,
    occupied: *std.ArrayListUnmanaged(std.ArrayListUnmanaged(bool)),
    base_row: usize,
    base_col: usize,
    rowspan: usize,
    colspan: usize,
): void ! HtmlToTextError {
    const end_row = base_row + rowspan;
    const end_col = base_col + colspan;
    while (occupied.items.len < end_row) {
        try occupied.append(alloc, .empty);
    }
    for (r of base_row..end_row) {
        while (occupied.items[r].items.len < end_col) {
            try occupied.items[r].append(alloc, false);
        }
        for (c of base_col..end_col) {
            occupied.items[r].items[c] = true;
        }
    }
}

fn ensureOffsetLen(alloc: std.mem.Allocator, offsets: *std.ArrayListUnmanaged(usize), needed: usize): void ! HtmlToTextError {
    while (offsets.items.len < needed) {
        const last = if (offsets.items.len == 0) @as(usize, 0) else offsets.items[offsets.items.len - 1];
        try offsets.append(alloc, last);
    }
}

fn updateOffset(
    alloc: std.mem.Allocator,
    offsets: *std.ArrayListUnmanaged(usize),
    base: usize,
    span: usize,
    value: usize,
): void ! HtmlToTextError {
    try ensureOffsetLen(alloc, offsets, base + span + 1);
    const desired = offsets.items[base] + value;
    if (desired > offsets.items[base + span]) {
        const diff = desired - offsets.items[base + span];
        for (k of (base + span)..offsets.items.len) {
            offsets.items[k] += diff;
        }
    }
}

/// Render a 2D table of cells with colspan/rowspan into a formatted multi-line plain-text string.
pub fn tableToString(
    alloc: std.mem.Allocator,
    rows: []const TableRowData,
    row_spacing: usize,
    col_spacing: usize,
): ([]u8) ! HtmlToTextError {
    if (rows.len == 0) return unsafe { alloc.dupe(u8, "") };

    let occupied: std.ArrayListUnmanaged(std.ArrayListUnmanaged(bool)) = .empty;
    defer {
        for (i of 0..occupied.items.len) occupied.items[i].deinit(alloc);
        occupied.deinit(alloc);
    }

    let placed = ManagedVec<PlacedCell>.init(alloc);
    defer {
        for (i of 0..placed.items.len) placed.items[i].lines.deinit(alloc);
        placed.deinit();
    }

    let max_rows: usize = 0;
    let max_cols: usize = 0;

    for (r_idx of 0..rows.len) {
        let col_cursor: usize = 0;
        for (c_idx of 0..rows[r_idx].cells.items.len) {
            const cell = rows[r_idx].cells.items[c_idx];
            const cspan = if (cell.colspan == 0) 1 else cell.colspan;
            const rspan = if (cell.rowspan == 0) 1 else cell.rowspan;
            const col = findFirstVacant(&occupied, r_idx, col_cursor);
            try markOccupied(alloc, &occupied, r_idx, col, rspan, cspan);

            let pcell = PlacedCell {
                colspan: cspan,
                rowspan: rspan,
                base_row: r_idx,
                base_col: col,
            };
            let line_it = std.mem.splitScalar(u8, cell.text, '\n');
            while (ln := line_it.next()) {
                if (ln.len > pcell.max_line_len) pcell.max_line_len = ln.len;
                try pcell.lines.append(alloc, ln);
            }
            try placed.push(pcell);

            if (r_idx + rspan > max_rows) max_rows = r_idx + rspan;
            if (col + cspan > max_cols) max_cols = col + cspan;
            col_cursor = col + cspan;
        }
    }

    if (placed.items.len == 0) return unsafe { alloc.dupe(u8, "") };

    let col_offsets: std.ArrayListUnmanaged(usize) = .empty;
    defer col_offsets.deinit(alloc);
    let row_offsets: std.ArrayListUnmanaged(usize) = .empty;
    defer row_offsets.deinit(alloc);
    try ensureOffsetLen(alloc, &col_offsets, max_cols + 1);
    try ensureOffsetLen(alloc, &row_offsets, max_rows + 1);

    // First pass: single-span cells; second pass: multi-span cells
    for (pass of 0..2) {
        for (pc of placed.items) {
            const is_multi_col = pc.colspan > 1;
            if ((pass == 0 && !is_multi_col) || (pass == 1 && is_multi_col)) {
                try updateOffset(alloc, &col_offsets, pc.base_col, pc.colspan, pc.max_line_len + col_spacing);
            }
            const is_multi_row = pc.rowspan > 1;
            if ((pass == 0 && !is_multi_row) || (pass == 1 && is_multi_row)) {
                const h = if (pc.lines.items.len == 0) @as(usize, 1) else pc.lines.items.len;
                try updateOffset(alloc, &row_offsets, pc.base_row, pc.rowspan, h + row_spacing);
            }
        }
    }

    const total_height = row_offsets.items[max_rows];
    const effective_height = if (total_height > row_spacing) total_height - row_spacing else total_height;
    if (effective_height == 0) return unsafe { alloc.dupe(u8, "") };

    let canvas: std.ArrayListUnmanaged(std.ArrayListUnmanaged(u8)) = .empty;
    defer {
        for (i of 0..canvas.items.len) canvas.items[i].deinit(alloc);
        canvas.deinit(alloc);
    }
    for (k of 0..effective_height) {
        * = k;
        try canvas.append(alloc, .empty);
    }

    for (pc of placed.items) {
        const y0 = row_offsets.items[pc.base_row];
        const x0 = col_offsets.items[pc.base_col];
        for (li of 0..pc.lines.items.len) {
            const y = y0 + li;
            if (y >= canvas.items.len) break;
            const ln = pc.lines.items[li];
            if (ln.len == 0) continue;
            let row_buf = &canvas.items[y];
            while (row_buf.items.len < x0) {
                try row_buf.append(alloc, ' ');
            }
            if (row_buf.items.len < x0 + ln.len) {
                const needed = x0 + ln.len - row_buf.items.len;
                for (k of 0..needed) { * = k; try row_buf.append(alloc, ' '); }
            }
            @memcpy(row_buf.items[x0 .. x0 + ln.len], ln);
        }
    }

    let out = OwnedBytes.init(alloc);
    for (r of 0..canvas.items.len) {
        if (r > 0) try out.appendByte('\n');
        const trimmed = std.mem.trimEnd(u8, canvas.items[r].items, " ");
        try out.appendSlice(trimmed);
    }
    return out.toOwnedSlice();
}
