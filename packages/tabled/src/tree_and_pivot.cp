// Hierarchical TreeTable, cross-tabulation PivotTable, and GroupByTable builders
// that produce standard `Table` instances ready for any `Style` / `Theme` / `TableOption`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { Entity, Position } from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { Color } from "./color.cp";
import { parseLooseFloat } from "./settings_pipeline.cp";
import { Table } from "./tables.cp";

/// A node in a `TreeTable` representing a hierarchical row with depth and arbitrary columns.
pub struct TreeRowNode {
    pub depth: usize,
    pub label: []u8,
    pub extra_cols: std.ArrayList([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator, depth: usize, label: []const u8, cols: []const []const u8): !TreeRowNode {
        let node = TreeRowNode {
            .depth = depth,
            .label = try unsafe { alloc.dupe(u8, label) },
        };
        errdefer node.deinit(alloc);
        for (c of cols) {
            try node.extra_cols.append(alloc, try unsafe { alloc.dupe(u8, c) });
        }
        return node;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.label); }
        for (c of _.extra_cols.items) unsafe { alloc.free(c); }
        _.extra_cols.deinit(alloc);
    }
}

/// Tree connector glyph set for `TreeTable`.
pub struct TreeGlyphs {
    pub branch: []const u8 = "├── ",
    pub last_branch: []const u8 = "└── ",
    pub vertical: []const u8 = "│   ",
    pub blank: []const u8 = "    ",

    pub static fn unicode(): TreeGlyphs {
        return TreeGlyphs {};
    }

    pub static fn ascii(): TreeGlyphs {
        return TreeGlyphs {
            .branch = "|-- ",
            .last_branch = "`-- ",
            .vertical = "|   ",
            .blank = "    ",
        };
    }
}

/// Builds a hierarchical tree-indented `Table` where column 0 displays tree connectors (`├──`, `└──`, `│`).
pub struct TreeTable {
    pub headers: std.ArrayList([]u8) = .empty,
    pub nodes: std.ArrayList(TreeRowNode) = .empty,
    pub glyphs: TreeGlyphs = TreeGlyphs.unicode(),

    pub static fn init(): TreeTable {
        return TreeTable {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (h of _.headers.items) unsafe { alloc.free(h); }
        _.headers.deinit(alloc);
        for (*n of _.nodes.items) n.deinit(alloc);
        _.nodes.deinit(alloc);
    }

    pub fn setHeaders(*_, alloc: std.mem.Allocator, hdrs: []const []const u8): !*TreeTable {
        for (h of _.headers.items) unsafe { alloc.free(h); }
        _.headers.clearRetainingCapacity();
        for (h of hdrs) {
            try _.headers.append(alloc, try unsafe { alloc.dupe(u8, h) });
        }
        return _;
    }

    pub fn setGlyphs(*_, g: TreeGlyphs): *TreeTable {
        _.glyphs = g;
        return _;
    }

    pub fn pushNode(*_, alloc: std.mem.Allocator, depth: usize, label: []const u8, cols: []const []const u8): !*TreeTable {
        try _.nodes.append(alloc, try TreeRowNode.init(alloc, depth, label, cols));
        return _;
    }

    /// Determines if node `idx` has a later sibling at `target_depth` before returning to a shallower depth.
    fn hasNextSiblingAt(idx: usize, target_depth: usize): bool {
        let j = idx + 1;
        while (j < _.nodes.items.len) {
            defer j += 1;
            const d = _.nodes.items[j].depth;
            if (d < target_depth) return false;
            if (d == target_depth) return true;
        }
        return false;
    }

    /// Materializes this `TreeTable` into a full `Table`.
    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        if (_.headers.items.len > 0) {
            let hslices = ManagedVec<[]const u8>.init(alloc);
            for (h of _.headers.items) try hslices.push(h);
            * = try b.pushRecord(alloc, hslices.items);
        }

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            defer i += 1;
            const node = &_.nodes.items[i];

            let label_buf = OwnedBytes.init(alloc);

            if (node.depth > 0) {
                let d: usize = 1;
                while (d < node.depth) {
                    defer d += 1;
                    if (_.hasNextSiblingAt(i, d)) {
                        try label_buf.appendSlice(_.glyphs.vertical);
                    } else {
                        try label_buf.appendSlice(_.glyphs.blank);
                    }
                }
                if (_.hasNextSiblingAt(i, node.depth)) {
                    try label_buf.appendSlice(_.glyphs.branch);
                } else {
                    try label_buf.appendSlice(_.glyphs.last_branch);
                }
            }
            try label_buf.appendSlice(node.label);

            let row_slices = ManagedVec<[]const u8>.init(alloc);
            try row_slices.push(label_buf.items);
            for (ec of node.extra_cols.items) {
                try row_slices.push(ec);
            }
            * = try b.pushRecord(alloc, row_slices.items);
        }

        return try b.build(alloc);
    }
}

/// Aggregation mode for `PivotTable`.
pub enum PivotAgg {
    Sum,
    Count,
    Avg,
    Min,
    Max,
    First,
    Last,
}

struct PivotCellAccum {
    pub count: usize = 0,
    pub sum: f64 = 0.0,
    pub min: f64 = 0.0,
    pub max: f64 = 0.0,
    pub first: f64 = 0.0,
    pub last: f64 = 0.0,

    pub fn add(*_, val: f64) {
        if (_.count == 0) {
            _.min = val;
            _.max = val;
            _.first = val;
        } else {
            if (val < _.min) _.min = val;
            if (val > _.max) _.max = val;
        }
        _.last = val;
        _.sum += val;
        _.count += 1;
    }

    pub fn resolve(agg: PivotAgg): f64 {
        switch (agg) {
            .Sum => return _.sum,
            .Count => return @floatFromInt(_.count),
            .Avg => return if (_.count == 0) 0.0 else _.sum / @as(f64, @floatFromInt(_.count)),
            .Min => return _.min,
            .Max => return _.max,
            .First => return _.first,
            .Last => return _.last,
        }
    }
}

/// Cross-tabulation / Pivot table builder from `(row_key, col_key, value)` records.
pub struct PivotTable {
    pub row_keys: std.ArrayList([]u8) = .empty,
    pub col_keys: std.ArrayList([]u8) = .empty,
    pub cells: std.AutoHashMapUnmanaged(Position, PivotCellAccum) = .{},
    pub agg: PivotAgg = .Sum,
    pub corner_label: []const u8 = "",
    pub include_totals: bool = false,
    pub empty_fill: []const u8 = "-",

    pub static fn init(agg: PivotAgg): PivotTable {
        return PivotTable { .agg = agg };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (rk of _.row_keys.items) unsafe { alloc.free(rk); }
        _.row_keys.deinit(alloc);
        for (ck of _.col_keys.items) unsafe { alloc.free(ck); }
        _.col_keys.deinit(alloc);
        _.cells.deinit(alloc);
    }

    pub fn setCornerLabel(*_, label: []const u8): *PivotTable {
        _.corner_label = label;
        return _;
    }

    pub fn setIncludeTotals(*_, on: bool): *PivotTable {
        _.include_totals = on;
        return _;
    }

    pub fn setEmptyFill(*_, fill: []const u8): *PivotTable {
        _.empty_fill = fill;
        return _;
    }

    fn findOrInsertKey(alloc: std.mem.Allocator, list: *std.ArrayList([]u8), key: []const u8): !usize {
        let i: usize = 0;
        while (i < list.items.len) {
            defer i += 1;
            if (std.mem.eql(u8, list.items[i], key)) return i;
        }
        try list.append(alloc, try unsafe { alloc.dupe(u8, key) });
        return list.items.len - 1;
    }

    /// Inserts a `(row_key, col_key, numeric_value)` observation into the pivot table.
    pub fn add(*_, alloc: std.mem.Allocator, row_key: []const u8, col_key: []const u8, value: f64): !void {
        const r = try findOrInsertKey(alloc, &_.row_keys, row_key);
        const c = try findOrInsertKey(alloc, &_.col_keys, col_key);
        const pos = Position.init(r, c);
        if (ptr := _.cells.getPtr(pos)) {
            ptr.add(value);
        } else {
            let acc = PivotCellAccum {};
            acc.add(value);
            try _.cells.put(alloc, pos, acc);
        }
    }

    /// Materializes the pivot table into a `Table`.
    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        // Header row
        let hdr = ManagedVec<[]const u8>.init(alloc);
        try hdr.push(_.corner_label);
        for (ck of _.col_keys.items) try hdr.push(ck);
        if (_.include_totals) try hdr.push("Total");
        * = try b.pushRecord(alloc, hdr.items);

        let col_totals = try unsafe { alloc.alloc(f64, _.col_keys.items.len) };
        defer { unsafe { alloc.free(col_totals); } }
        @memset(col_totals, 0.0);
        let grand_total: f64 = 0.0;

        let r: usize = 0;
        while (r < _.row_keys.items.len) {
            defer r += 1;
            let owned: std.ArrayList([]u8) = .empty;
            defer {
                for (s of owned.items) unsafe { alloc.free(s); }
                owned.deinit(alloc);
            }
            let row_slices = ManagedVec<[]const u8>.init(alloc);

            try row_slices.push(_.row_keys.items[r]);
            let row_sum: f64 = 0.0;

            let c: usize = 0;
            while (c < _.col_keys.items.len) {
                defer c += 1;
                if (acc := _.cells.get(Position.init(r, c))) {
                    const val = acc.resolve(_.agg);
                    row_sum += val;
                    col_totals[c] += val;
                    const s = try formatPivotNumber(alloc, val, _.agg == .Count);
                    try owned.append(alloc, s);
                    try row_slices.push(s);
                } else {
                    try row_slices.push(_.empty_fill);
                }
            }

            if (_.include_totals) {
                grand_total += row_sum;
                const s = try formatPivotNumber(alloc, row_sum, _.agg == .Count);
                try owned.append(alloc, s);
                try row_slices.push(s);
            }

            * = try b.pushRecord(alloc, row_slices.items);
        }

        if (_.include_totals && _.row_keys.items.len > 0) {
            let owned: std.ArrayList([]u8) = .empty;
            defer {
                for (s of owned.items) unsafe { alloc.free(s); }
                owned.deinit(alloc);
            }
            let tot_slices = ManagedVec<[]const u8>.init(alloc);
            try tot_slices.push("Total");
            let c: usize = 0;
            while (c < col_totals.len) {
                defer c += 1;
                const s = try formatPivotNumber(alloc, col_totals[c], _.agg == .Count);
                try owned.append(alloc, s);
                try tot_slices.push(s);
            }
            const gs = try formatPivotNumber(alloc, grand_total, _.agg == .Count);
            try owned.append(alloc, gs);
            try tot_slices.push(gs);
            * = try b.pushRecord(alloc, tot_slices.items);
        }

        return try b.build(alloc);
    }
}

fn formatPivotNumber(alloc: std.mem.Allocator, val: f64, is_int: bool): ![]u8 {
    if (is_int) {
        const iv: i64 = @intFromFloat(val);
        return try std.fmt.allocPrint(alloc, "{d}", .{ iv });
    }
    return try std.fmt.allocPrint(alloc, "{d:.2}", .{ val });
}

/// Groups rows of an existing `Table` by `key_col`, inserting spanning group sub-headers.
pub struct GroupByTable {
    pub static fn groupByColumn(
        alloc: std.mem.Allocator,
        src: *const Table,
        key_col: usize,
        has_header: bool,
    ): !Table {
        let out = try Table.empty(alloc);
        errdefer out.deinit(alloc);

        const n_rows = src.countRows();
        const n_cols = src.countColumns();
        if (n_rows == 0 || n_cols == 0 || key_col >= n_cols) return out;

        const start_row: usize = if (has_header) 1 else 0;
        if (has_header) {
            let hdr = ManagedVec<[]const u8>.init(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try hdr.push(src.records.getText(Position.init(0, c)));
            }
            try out.records.pushRow(alloc, hdr.items);
        }

        // Collect distinct group keys in order of first appearance
        let groups = ManagedVec<[]const u8>.init(alloc);
        let r = start_row;
        while (r < n_rows) {
            defer r += 1;
            const k = src.records.getText(Position.init(r, key_col));
            let found = false;
            for (g of groups.items) {
                if (std.mem.eql(u8, g, k)) {
                    found = true;
                    break;
                }
            }
            if (!found) try groups.push(k);
        }

        for (grp of groups.items) {
            // Spanning group header row
            const grp_row_idx = out.countRows();
            let grp_cells = ManagedVec<[]const u8>.init(alloc);
            const banner = try std.fmt.allocPrint(alloc, "[ {s} ]", .{ grp });
            defer { unsafe { alloc.free(banner); } }
            try grp_cells.push(banner);
            let c: usize = 1;
            while (c < n_cols) {
                defer c += 1;
                try grp_cells.push("");
            }
            try out.records.pushRow(alloc, grp_cells.items);
            if (n_cols > 1) {
                try out.cfg.setColumnSpan(alloc, Position.init(grp_row_idx, 0), n_cols);
            }
            try Color.FG_CYAN.applyEntity(alloc, &out.cfg, Entity.row(grp_row_idx));

            // Append all rows belonging to `grp`
            r = start_row;
            while (r < n_rows) {
                defer r += 1;
                if (std.mem.eql(u8, src.records.getText(Position.init(r, key_col)), grp)) {
                    let row_cells = ManagedVec<[]const u8>.init(alloc);
                    c = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        try row_cells.push(src.records.getText(Position.init(r, c)));
                    }
                    try out.records.pushRow(alloc, row_cells.items);
                }
            }
        }

        return out;
    }
}
