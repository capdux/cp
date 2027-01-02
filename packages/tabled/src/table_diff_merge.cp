// Structured `TablePatch`, reversible cell-level patches, and 3-way table merging (`TableMerge3`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Entity, Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Color } from "./color.cp";
import { Table } from "./tables.cp";

/// A single reversible cell edit operation.
pub struct CellPatch {
    pub pos: Position,
    pub old_value: []u8,
    pub new_value: []u8,

    pub static fn init(alloc: std.mem.Allocator, pos: Position, old_v: []const u8, new_v: []const u8): !CellPatch {
        const o = try unsafe { alloc.dupe(u8, old_v) };
        errdefer { unsafe { alloc.free(o); } }
        const n = try unsafe { alloc.dupe(u8, new_v) };
        return CellPatch { .pos = pos, .old_value = o, .new_value = n };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.old_value); }
        unsafe { alloc.free(_.new_value); }
    }
}

/// Collection of cell edits representing the delta between two `Table` versions.
/// Can be applied forward (`apply`), reverted backward (`revert`), or formatted as a change-log `Table`.
pub struct TablePatch {
    pub edits: ManagedVec<CellPatch>? = null,

    pub static fn init(): TablePatch {
        return TablePatch {};
    }

    fn ensureEdits(*_, alloc: std.mem.Allocator): *ManagedVec<CellPatch> {
        if (_.edits == null) {
            _.edits = ManagedVec<CellPatch>.init(alloc);
        }
        return &_.edits.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.edits != null) {
            for (*e of _.edits.?.items) e.deinit(alloc);
            _.edits.?.deinit();
            _.edits = null;
        }
    }

    pub fn isEmpty(): bool {
        if (es := _.edits) return es.items.len == 0;
        return true;
    }

    pub fn count(): usize {
        if (es := _.edits) return es.items.len;
        return 0;
    }

    /// Computes the cell-by-cell patch transforming `base` into `target`.
    pub static fn compute(alloc: std.mem.Allocator, base: *const Table, target: *const Table): !TablePatch {
        let patch = TablePatch.init();
        errdefer patch.deinit(alloc);

        const rows = if (base.countRows() < target.countRows()) base.countRows() else target.countRows();
        const cols = if (base.countColumns() < target.countColumns()) base.countColumns() else target.countColumns();

        let r: usize = 0;
        while (r < rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const ov = base.records.getText(pos);
                const nv = target.records.getText(pos);
                if (!std.mem.eql(u8, ov, nv)) {
                    try patch.ensureEdits(alloc).push(try CellPatch.init(alloc, pos, ov, nv));
                }
            }
        }
        return patch;
    }

    /// Applies all edits in this patch forward onto `table`.
    pub fn apply(alloc: std.mem.Allocator, table: *Table): !usize {
        let applied: usize = 0;
        if (es := _.edits) {
            for (e of es.items) {
                if (e.pos.row < table.countRows() && e.pos.col < table.countColumns()) {
                    try table.records.setCell(alloc, e.pos, e.new_value);
                    applied += 1;
                }
            }
        }
        if (applied > 0) table.dims.clear();
        return applied;
    }

    /// Reverts all edits in this patch backward onto `table` (restoring `old_value`).
    pub fn revert(alloc: std.mem.Allocator, table: *Table): !usize {
        let reverted: usize = 0;
        if (es := _.edits) {
            let i = es.items.len;
            while (i > 0) {
                i -= 1;
                const e = es.items[i];
                if (e.pos.row < table.countRows() && e.pos.col < table.countColumns()) {
                    try table.records.setCell(alloc, e.pos, e.old_value);
                    reverted += 1;
                }
            }
        }
        if (reverted > 0) table.dims.clear();
        return reverted;
    }

    /// Renders this patch as a structured audit-log `Table` (`Row | Col | Old | New`).
    pub fn toAuditTable(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [4][]const u8 = ["Row", "Col", "Old", "New"];
        * = try b.pushRecord(alloc, &hdr);

        if (es := _.edits) {
            for (e of es.items) {
                const sr = try std.fmt.allocPrint(alloc, "{d}", .{ e.pos.row });
                defer { unsafe { alloc.free(sr); } }
                const sc = try std.fmt.allocPrint(alloc, "{d}", .{ e.pos.col });
                defer { unsafe { alloc.free(sc); } }
                const row: [4][]const u8 = [sr, sc, e.old_value, e.new_value];
                * = try b.pushRecord(alloc, &row);
            }
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        let r: usize = 1;
        while (r < tbl.countRows()) {
            defer r += 1;
            try Color.FG_RED.applyEntity(alloc, &tbl.cfg, Entity.cell(r, 2));
            try Color.FG_GREEN.applyEntity(alloc, &tbl.cfg, Entity.cell(r, 3));
        }
        return tbl;
    }
}

/// Conflict resolution strategy for 3-way table merging.
pub enum ConflictStrategy {
    PreferOurs,
    PreferTheirs,
    MarkConflict,
}

/// Result of a 3-way merge between `base`, `ours`, and `theirs`.
pub struct Merge3Result {
    pub merged: Table,
    pub conflicts: ManagedVec<Position>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.merged.deinit(alloc);
        _.conflicts.deinit();
    }

    pub fn hasConflicts(): bool {
        return _.conflicts.items.len > 0;
    }
}

/// Performs a 3-way cell-level merge of `ours` and `theirs` against a common ancestor `base`.
pub struct TableMerge3 {
    pub static fn merge(
        alloc: std.mem.Allocator,
        base: *const Table,
        ours: *const Table,
        theirs: *const Table,
        strategy: ConflictStrategy,
    ): !Merge3Result {
        const rows = base.countRows();
        const cols = base.countColumns();

        let out = try Table.empty(alloc);
        errdefer out.deinit(alloc);
        let conflicts = ManagedVec<Position>.init(alloc);

        let r: usize = 0;
        while (r < rows) {
            defer r += 1;
            let owned = ManagedVec<[]u8>.init(alloc);
            defer {
                for (s of owned.items) unsafe { alloc.free(s); }
                owned.deinit();
            }
            let row_slices = ManagedVec<[]const u8>.init(alloc);

            let c: usize = 0;
            while (c < cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const bv = base.records.getText(pos);
                const ov = if (r < ours.countRows() && c < ours.countColumns()) ours.records.getText(pos) else bv;
                const tv = if (r < theirs.countRows() && c < theirs.countColumns()) theirs.records.getText(pos) else bv;

                const o_changed = !std.mem.eql(u8, ov, bv);
                const t_changed = !std.mem.eql(u8, tv, bv);

                if (!o_changed && !t_changed) {
                    try row_slices.push(bv);
                } else if (o_changed && !t_changed) {
                    try row_slices.push(ov);
                } else if (!o_changed && t_changed) {
                    try row_slices.push(tv);
                } else if (std.mem.eql(u8, ov, tv)) {
                    try row_slices.push(ov);
                } else {
                    try conflicts.push(pos);
                    switch (strategy) {
                        .PreferOurs => try row_slices.push(ov),
                        .PreferTheirs => try row_slices.push(tv),
                        .MarkConflict => {
                            const marked = try std.fmt.allocPrint(alloc, "<<<{s}|||{s}>>>", .{ ov, tv });
                            try owned.push(marked);
                            try row_slices.push(marked);
                            try Color.FG_RED.applyEntity(alloc, &out.cfg, Entity.cell(r, c));
                        },
                    }
                }
            }

            try out.records.pushRow(alloc, row_slices.items);
        }

        return Merge3Result {
            .merged = out,
            .conflicts = conflicts,
        };
    }
}
