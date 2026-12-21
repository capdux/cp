// Height constraints and transformations: CellHeightIncrease, CellHeightLimit,
// TableHeightIncrease, TableHeightLimit, and HeightList.
// Ported from `tabled/src/settings/height/{mod.rs, cell_height_increase.rs, cell_height_limit.rs, height_list.rs, table_height_increase.rs, table_height_limit.rs, util.rs}`.

const std = @import("std");
import {
    Position,
    SpannedConfig,
    countLines,
} from "../../papergrid/src/index.cp";
import { CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Measurement, Peaker } from "./peaker.cp";
import { increaseLines, limitLines, copyStruct } from "./util.cp";

/// Increases the height of a single cell (or row) to at least `height` lines.
/// Mirrors `tabled::settings::height::CellHeightIncrease`.
pub struct CellHeightIncrease {
    pub height: Measurement,

    pub static fn new(h: usize): CellHeightIncrease {
        return CellHeightIncrease { .height = Measurement.exact(h) };
    }

    pub static fn withMeasurement(m: Measurement): CellHeightIncrease {
        return CellHeightIncrease { .height = m };
    }

    pub fn applyCell(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        pos: Position,
    ): !void {
        const target_h = switch (_.height) {
            .Exact => |v| v,
            else => try _.height.measureHeight(alloc, records.asVecRecords(), cfg),
        };
        const pad = cfg.getPadding(pos);
        const pad_v = pad.top.size + pad.bottom.size;
        const content_h = if (target_h > pad_v) target_h - pad_v else 0;
        const orig = records.getText(pos);
        if (countLines(orig) < content_h) {
            const expanded = try increaseLines(alloc, orig, content_h);
            defer { unsafe { alloc.free(expanded); } }
            try records.setCell(alloc, pos, expanded);
        }
    }
}

/// Limits the height of a single cell (or row) to at most `height` lines.
/// Mirrors `tabled::settings::height::CellHeightLimit`.
pub struct CellHeightLimit {
    pub height: Measurement,

    pub static fn new(h: usize): CellHeightLimit {
        return CellHeightLimit { .height = Measurement.exact(h) };
    }

    pub static fn withMeasurement(m: Measurement): CellHeightLimit {
        return CellHeightLimit { .height = m };
    }

    pub fn applyCell(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        pos: Position,
    ): !void {
        const target_h = switch (_.height) {
            .Exact => |v| v,
            else => try _.height.measureHeight(alloc, records.asVecRecords(), cfg),
        };
        const pad = cfg.getPadding(pos);
        const pad_v = pad.top.size + pad.bottom.size;
        const content_h = if (target_h > pad_v) target_h - pad_v else 0;
        const orig = records.getText(pos);
        if (countLines(orig) > content_h) {
            const limited = try limitLines(alloc, orig, content_h);
            defer { unsafe { alloc.free(limited); } }
            try records.setCell(alloc, pos, limited);
        }
    }
}

/// Increases total table height to at least `height` lines, distributing extra lines across rows.
/// Mirrors `tabled::settings::height::TableHeightIncrease`.
pub struct TableHeightIncrease {
    pub height: Measurement,
    pub priority: Peaker = Peaker.none(),

    pub static fn new(h: usize): TableHeightIncrease {
        return TableHeightIncrease { .height = Measurement.exact(h) };
    }

    pub static fn withMeasurement(m: Measurement): TableHeightIncrease {
        return TableHeightIncrease { .height = m };
    }

    pub fn setPriority(p: Peaker): TableHeightIncrease {
        let copy = copyStruct(TableHeightIncrease, _);
        copy.priority = p;
        return copy;
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_rows = records.countRows();
        if (n_rows == 0) return;

        try dims.reestimate(alloc, records.asVecRecords(), cfg);
        const current_total = dims.totalHeight(cfg);
        const target_total = _.height.resolve(current_total, dims.getHeights());

        if (current_total >= target_total) {
            return;
        }

        let row_heights = try unsafe { alloc.dupe(usize, dims.getHeights()) };
        defer { unsafe { alloc.free(row_heights); } }

        let peaker = _.priority;
        const extra = target_total - current_total;
        * = peaker.growValues(row_heights, extra);
        try dims.setHeights(alloc, row_heights);
    }
}

/// Limits total table height to at most `height` lines by truncating multi-line rows.
/// Mirrors `tabled::settings::height::TableHeightLimit`.
pub struct TableHeightLimit {
    pub height: Measurement,
    pub priority: Peaker = Peaker.none(),

    pub static fn new(h: usize): TableHeightLimit {
        return TableHeightLimit { .height = Measurement.exact(h) };
    }

    pub static fn withMeasurement(m: Measurement): TableHeightLimit {
        return TableHeightLimit { .height = m };
    }

    pub fn setPriority(p: Peaker): TableHeightLimit {
        let copy = copyStruct(TableHeightLimit, _);
        copy.priority = p;
        return copy;
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        if (n_rows == 0 || n_cols == 0) return;

        try dims.reestimate(alloc, records.asVecRecords(), cfg);
        const current_total = dims.totalHeight(cfg);
        const target_total = _.height.resolve(current_total, dims.getHeights());

        if (current_total <= target_total) {
            return;
        }

        let row_heights = try unsafe { alloc.dupe(usize, dims.getHeights()) };
        defer { unsafe { alloc.free(row_heights); } }

        let min_heights = try unsafe { alloc.alloc(usize, n_rows) };
        defer { unsafe { alloc.free(min_heights); } }
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            const pad = cfg.getPadding(Position.init(r, 0));
            min_heights[r] = pad.top.size + pad.bottom.size;
        }

        let peaker = _.priority;
        const deficit = current_total - target_total;
        * = peaker.shrinkValues(row_heights, min_heights, deficit);

        r = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const pad = cfg.getPadding(pos);
                const pad_v = pad.top.size + pad.bottom.size;
                const avail = if (row_heights[r] > pad_v) row_heights[r] - pad_v else 0;
                const orig = records.getText(pos);
                if (countLines(orig) > avail) {
                    const limited = try limitLines(alloc, orig, avail);
                    defer { unsafe { alloc.free(limited); } }
                    try records.setCell(alloc, pos, limited);
                }
            }
        }

        try dims.setHeights(alloc, row_heights);
    }
}

/// Explicitly assigns a list of fixed row heights.
/// Mirrors `tabled::settings::height::HeightList`.
pub struct HeightList {
    pub heights: []const usize,

    pub static fn new(heights: []const usize): HeightList {
        return HeightList { .heights = heights };
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_rows = records.countRows();
        if (n_rows == 0) return;

        try dims.estimate(alloc, records.asVecRecords(), cfg);
        let row_heights = try unsafe { alloc.dupe(usize, dims.getHeights()) };
        defer { unsafe { alloc.free(row_heights); } }

        let r: usize = 0;
        while (r < n_rows && r < _.heights.len) {
            defer r += 1;
            row_heights[r] = _.heights[r];
        }
        try dims.setHeights(alloc, row_heights);
    }
}

/// Unified `Height` namespace & tagged union.
/// Mirrors `tabled::settings::Height`.
pub enum HeightTag {
    Increase,
    Limit,
    List,
    CellIncrease,
    CellLimit,
}

pub const Height = union(HeightTag) {
    Increase: TableHeightIncrease,
    Limit: TableHeightLimit,
    List: HeightList,
    CellIncrease: CellHeightIncrease,
    CellLimit: CellHeightLimit,

    pub static fn increase(h: usize): Height {
        return Height { .Increase = TableHeightIncrease.new(h) };
    }

    pub static fn limit(h: usize): Height {
        return Height { .Limit = TableHeightLimit.new(h) };
    }

    pub static fn list(heights: []const usize): Height {
        return Height { .List = HeightList.new(heights) };
    }

    pub static fn cellHeightIncrease(h: usize): Height {
        return Height { .CellIncrease = CellHeightIncrease.new(h) };
    }

    pub static fn cellHeightLimit(h: usize): Height {
        return Height { .CellLimit = CellHeightLimit.new(h) };
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        switch (_) {
            .Increase => |inc| try inc.applyTable(alloc, records, cfg, dims),
            .Limit => |lim| try lim.applyTable(alloc, records, cfg, dims),
            .List => |lst| try lst.applyTable(alloc, records, cfg, dims),
            .CellIncrease => |ci| {
                let r: usize = 0;
                while (r < records.countRows()) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < records.countColumns()) {
                        defer c += 1;
                        try ci.applyCell(alloc, records, cfg, Position.init(r, c));
                    }
                }
                dims.clearHeight();
            },
            .CellLimit => |cl| {
                let r: usize = 0;
                while (r < records.countRows()) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < records.countColumns()) {
                        defer c += 1;
                        try cl.applyCell(alloc, records, cfg, Position.init(r, c));
                    }
                }
                dims.clearHeight();
            },
        }
    }

    pub fn applyCell(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
        pos: Position,
    ): !void {
        switch (_) {
            .CellIncrease => |ci| {
                try ci.applyCell(alloc, records, cfg, pos);
                dims.clearHeight();
            },
            .CellLimit => |cl| {
                try cl.applyCell(alloc, records, cfg, pos);
                dims.clearHeight();
            },
            .Increase => |inc| {
                const ci = CellHeightIncrease.withMeasurement(inc.height);
                try ci.applyCell(alloc, records, cfg, pos);
                dims.clearHeight();
            },
            .Limit => |lim| {
                const cl = CellHeightLimit.withMeasurement(lim.height);
                try cl.applyCell(alloc, records, cfg, pos);
                dims.clearHeight();
            },
            .List => |lst| try lst.applyTable(alloc, records, cfg, dims),
        }
    }
};
