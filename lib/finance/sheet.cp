// Source: cp/lib/sheet/sheet.cp (Spreadsheet Engine with DAG Topological Recalculation)
// Pure CP spreadsheet container with bidirectional dependency graph, Kahn topological sort
// cycle detection (`CycleDetected`), cascading formula recalculation, and CSV export.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedAutoMap } from "cap:col";
import {
    SheetError,
    CellCoord,
    CellValue,
    CellLookup,
    parseAndExtractDeps,
    evaluateFormula,
} from "./formula.cp";

enum CellKind {
    Empty,
    Number: f64,
    Text: []u8,
    Formula: FormulaData,
}

struct FormulaData {
    expr: []u8,
    deps: ManagedVec<u64>,
    cached: CellValue,
    dirty: bool,
}

type DepList = ManagedVec<u64>;

/// Pure CP spreadsheet with A1..ZZ9999 cell addressing and DAG topological recalculation.
pub struct Spreadsheet {
    alloc: std.mem.Allocator,
    cells: ManagedAutoMap<u64, CellKind>,
    dependents: ManagedAutoMap<u64, DepList>,

    /// Initialize an empty spreadsheet bound to `alloc`.
    pub static fn init(alloc: std.mem.Allocator): Spreadsheet {
        return Spreadsheet{
            alloc: alloc,
            cells: ManagedAutoMap<u64, CellKind>.init(alloc),
            dependents: ManagedAutoMap<u64, DepList>.init(alloc),
        };
    }

    fn freeCellKind(*_, kind: *CellKind) {
        switch (kind.*) {
            .Empty, .Number => {},
            .Text s => {
                unsafe {
                    _.alloc.free(s);
                }
            },
            .Formula => |*f| {
                unsafe {
                    _.alloc.free(f.expr);
                }
                f.deps.deinit();
                switch (f.cached) {
                    .Text cs => {
                        unsafe {
                            _.alloc.free(cs);
                        }
                    },
                    else => {},
                }
            },
        }
    }

    /// Release all owned cell strings, formula expressions, dependency edges, and maps.
    pub fn deinit(*_) {
        let s: usize = 0;
        while (s < _.cells.slotCount()) : (s += 1) {
            if (_.cells.isOccupied(s)) {
                _.freeCellKind(_.cells.valuePtrAt(s));
            }
        }
        _.cells.deinit();

        let ds: usize = 0;
        while (ds < _.dependents.slotCount()) : (ds += 1) {
            if (_.dependents.isOccupied(ds)) {
                _.dependents.valuePtrAt(ds).deinit();
            }
        }
        _.dependents.deinit();
    }

    fn removeDependentEdge(*_, upstream: u64, downstream: u64) {
        if (list := _.dependents.getPtr(upstream)) {
            let i: usize = 0;
            while (i < list.items.len) {
                if (list.items[i] == downstream) {
                    * = list.swapRemove(i);
                } else {
                    i += 1;
                }
            }
        }
    }

    fn addDependentEdge(*_, upstream: u64, downstream: u64): ! {
        if (list := _.dependents.getPtr(upstream)) {
            for (existing of list.items) {
                if (existing == downstream) return;
            }
            list.push(downstream) catch return SheetError.OutOfMemory;
            return;
        }
        _.dependents.put(upstream, ManagedVec<u64>.init(_.alloc)) catch return SheetError.OutOfMemory;
        if (list := _.dependents.getPtr(upstream)) {
            list.push(downstream) catch return SheetError.OutOfMemory;
        }
    }

    /// Remove old formula dependency edges and free the existing cell payload if present.
    fn clearExistingCell(*_, key: u64) {
        if (existing := _.cells.getPtr(key)) {
            switch (existing.*) {
                .Formula => |*f| {
                    for (dep_key of f.deps.items) {
                        _.removeDependentEdge(dep_key, key);
                    }
                },
                else => {},
            }
            _.freeCellKind(existing);
            existing.* = .Empty;
        }
    }

    /// Mark all transitive downstream formula cells as `dirty = true` using BFS.
    fn markDownstreamDirty(*_, start_key: u64): ! {
        let queue = ManagedVec<u64>.init(_.alloc);
        defer queue.deinit();
        let visited = ManagedAutoMap<u64, u8>.init(_.alloc);
        defer visited.deinit();

        queue.push(start_key) catch return SheetError.OutOfMemory;
        visited.put(start_key, 1) catch return SheetError.OutOfMemory;

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            if (dep_list := _.dependents.getPtr(cur)) {
                for (nxt of dep_list.items) {
                    if (!visited.contains(nxt)) {
                        visited.put(nxt, 1) catch return SheetError.OutOfMemory;
                        queue.push(nxt) catch return SheetError.OutOfMemory;
                        if (cell := _.cells.getPtr(nxt)) {
                            switch (cell.*) {
                                .Formula => |*f| {
                                    f.dirty = true;
                                },
                                else => {},
                            }
                        }
                    }
                }
            }
        }
    }

    /// Set cell `ref_str` to a numeric value and mark downstream formulas dirty.
    pub fn setNumber(*_, ref_str: string, val: f64): ! {
        const coord = CellCoord.parseRef(ref_str)?;
        const key = coord.key();
        _.clearExistingCell(key);
        _.cells.put(key, CellKind.Number(val)) catch return SheetError.OutOfMemory;
        _.markDownstreamDirty(key)?;
    }

    /// Set cell `ref_str` to a text string (copied) and mark downstream formulas dirty.
    pub fn setText(*_, ref_str: string, text: string): ! {
        const coord = CellCoord.parseRef(ref_str)?;
        const key = coord.key();
        const owned = unsafe { _.alloc.dupe(u8, text) } catch return SheetError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(owned);
            }
        }

        _.clearExistingCell(key);
        _.cells.put(key, CellKind.Text(owned)) catch return SheetError.OutOfMemory;
        _.markDownstreamDirty(key)?;
    }

    /// Set cell `ref_str` to a formula expression (`=` prefix optional) and update DAG edges.
    pub fn setFormula(*_, ref_str: string, raw_expr: string): ! {
        const coord = CellCoord.parseRef(ref_str)?;
        const key = coord.key();

        let new_deps = ManagedVec<u64>.init(_.alloc);
        errdefer new_deps.deinit();

        const norm_expr = parseAndExtractDeps(_.alloc, raw_expr, *new_deps)?;
        const owned_expr = unsafe { _.alloc.dupe(u8, norm_expr) } catch return SheetError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(owned_expr);
            }
        }

        _.clearExistingCell(key);

        for (dep_key of new_deps.items) {
            _.addDependentEdge(dep_key, key)?;
        }

        _.cells.put(key, CellKind.Formula(FormulaData{
            expr: owned_expr,
            deps: new_deps,
            cached: .Empty,
            dirty: true,
        })) catch return SheetError.OutOfMemory;
        _.markDownstreamDirty(key)?;
    }

    /// Clear cell `ref_str` back to `Empty` and mark downstream formulas dirty.
    pub fn clear(*_, ref_str: string): ! {
        const coord = CellCoord.parseRef(ref_str)?;
        const key = coord.key();
        _.clearExistingCell(key);
        * = _.cells.remove(key);
        _.markDownstreamDirty(key)?;
    }

    static fn lookupCellByKey(ctx: *const anyopaque, key: u64): CellValue {
        const sheet = unsafe { ctx as *const Spreadsheet! };
        if (cell := sheet.cells.get(key)) {
            return switch (cell) {
                .Empty => .Empty,
                .Number v => CellValue.Number(v),
                .Text s => CellValue.Text(s),
                .Formula f => f.cached,
            };
        }
        return .Empty;
    }

    /// Topologically recalculate all dirty formula cells via Kahn's algorithm.
    /// Returns the number of formula cells recalculated, or `CycleDetected` on cycles.
    pub fn recalculate(*_): usize ! SheetError {
        let dirty_set = ManagedAutoMap<u64, u8>.init(_.alloc);
        defer dirty_set.deinit();

        let slot: usize = 0;
        while (slot < _.cells.slotCount()) : (slot += 1) {
            if (_.cells.isOccupied(slot)) {
                switch (_.cells.valueAt(slot)) {
                    .Formula f => {
                        if (f.dirty) {
                            dirty_set.put(_.cells.keyAt(slot), 1) catch return SheetError.OutOfMemory;
                        }
                    },
                    else => {},
                }
            }
        }

        const total_dirty = dirty_set.count();
        if (total_dirty == 0) {
            return 0;
        }

        let in_degree = ManagedAutoMap<u64, usize>.init(_.alloc);
        defer in_degree.deinit();

        let queue = ManagedVec<u64>.init(_.alloc);
        defer queue.deinit();

        let ds: usize = 0;
        while (ds < dirty_set.slotCount()) : (ds += 1) {
            if (dirty_set.isOccupied(ds)) {
                const key = dirty_set.keyAt(ds);
                let deg: usize = 0;
                if (cell := _.cells.getPtr(key)) {
                    switch (cell.*) {
                        .Formula f => {
                            for (dep_key of f.deps.items) {
                                if (dirty_set.contains(dep_key)) {
                                    deg += 1;
                                }
                            }
                        },
                        else => {},
                    }
                }
                in_degree.put(key, deg) catch return SheetError.OutOfMemory;
                if (deg == 0) {
                    queue.push(key) catch return SheetError.OutOfMemory;
                }
            }
        }

        const lookup = CellLookup{
            ctx: unsafe { _ as *const anyopaque! },
            get_fn: Spreadsheet.lookupCellByKey,
        };

        let processed: usize = 0;
        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            processed += 1;

            if (cell := _.cells.getPtr(cur)) {
                switch (cell.*) {
                    .Formula => |*f| {
                        let tmp_arena = std.heap.ArenaAllocator.init(_.alloc);
                        defer tmp_arena.deinit();
                        const eval_val = evaluateFormula(tmp_arena.allocator(), f.expr, lookup)?;
                        let owned_val: CellValue = eval_val;
                        switch (eval_val) {
                            .Text s => {
                                const dup = unsafe { _.alloc.dupe(u8, s) } catch return SheetError.OutOfMemory;
                                owned_val = CellValue.Text(dup);
                            },
                            else => {},
                        }
                        switch (f.cached) {
                            .Text old_s => {
                                unsafe {
                                    _.alloc.free(old_s);
                                }
                            },
                            else => {},
                        }
                        f.cached = owned_val;
                        f.dirty = false;
                    },
                    else => {},
                }
            }

            if (dep_list := _.dependents.getPtr(cur)) {
                for (nxt of dep_list.items) {
                    if (deg_ptr := in_degree.getPtr(nxt)) {
                        if (deg_ptr.* > 0) {
                            deg_ptr.* -= 1;
                            if (deg_ptr.* == 0) {
                                queue.push(nxt) catch return SheetError.OutOfMemory;
                            }
                        }
                    }
                }
            }
        }

        if (processed < total_dirty) {
            return SheetError.CycleDetected;
        }

        return processed;
    }

    /// Get the current value of cell `ref_str` (for formulas, returns the cached value).
    pub fn getValue(ref_str: string): CellValue ! SheetError {
        const coord = CellCoord.parseRef(ref_str)?;
        const key = coord.key();
        if (cell := _.cells.get(key)) {
            return switch (cell) {
                .Empty => .Empty,
                .Number v => CellValue.Number(v),
                .Text s => CellValue.Text(s),
                .Formula f => f.cached,
            };
        }
        return .Empty;
    }

    /// Get the numeric value of cell `ref_str`, returning `null` if Empty or `TypeMismatch` if Text.
    pub fn getNumber(ref_str: string): f64? ! SheetError {
        const val = _.getValue(ref_str)?;
        return switch (val) {
            .Empty => null,
            .Number n => n,
            .Text => SheetError.TypeMismatch,
        };
    }

    static fn appendCsvText(out: *OwnedBytes, s: string): void ! SheetError {
        let needs_quote = false;
        for (ch of s) {
            if (ch == ',' || ch == '"' || ch == '\n' || ch == '\r') {
                needs_quote = true;
                break;
            }
        }
        if (!needs_quote) {
            out.appendSlice(s) catch return SheetError.OutOfMemory;
            return;
        }
        out.appendByte('"') catch return SheetError.OutOfMemory;
        for (ch of s) {
            if (ch == '"') {
                out.appendSlice("\"\"") catch return SheetError.OutOfMemory;
            } else {
                out.appendByte(ch) catch return SheetError.OutOfMemory;
            }
        }
        out.appendByte('"') catch return SheetError.OutOfMemory;
    }

    /// Export evaluated cells in `[0..max_row, 0..max_col)` as a CSV byte slice owned by `alloc`.
    pub fn toCsv(alloc: std.mem.Allocator, max_row: usize, max_col: usize): ([]u8) ! SheetError {
        let out = OwnedBytes.init(alloc);
        defer out.deinit();

        if (max_row == 0 || max_col == 0) {
            return out.toOwnedSlice() catch return SheetError.OutOfMemory;
        }

        let r: usize = 0;
        while (r < max_row) : (r += 1) {
            if (r > 0) {
                out.appendByte('\n') catch return SheetError.OutOfMemory;
            }
            let c: usize = 0;
            while (c < max_col) : (c += 1) {
                if (c > 0) {
                    out.appendByte(',') catch return SheetError.OutOfMemory;
                }
                const coord = CellCoord{ row: r, col: c };
                const key = coord.key();
                if (cell := _.cells.get(key)) {
                    const val: CellValue = switch (cell) {
                        .Empty => .Empty,
                        .Number v => CellValue.Number(v),
                        .Text s => CellValue.Text(s),
                        .Formula f => f.cached,
                    };
                    switch (val) {
                        .Empty => {},
                        .Number v => {
                            out.appendFmt("{d}", .{v}) catch return SheetError.OutOfMemory;
                        },
                        .Text s => {
                            Spreadsheet.appendCsvText(*out, s)?;
                        },
                    }
                }
            }
        }

        return out.toOwnedSlice() catch return SheetError.OutOfMemory;
    }
}
