// Width constraints and transformations: Wrap, Truncate, MinWidth (increase), Justify, and WidthList.
// Ported from `tabled/src/settings/width/{mod.rs, wrap.rs, truncate.rs, min_width.rs, justify.rs, width_list.rs, util.rs}`.

const std = @import("std");
import {
    ANSIStr,
    Entity,
    Position,
    SpannedConfig,
    VecRecords,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Measurement, Peaker } from "./peaker.cp";
import { truncateMultiline, wrapText, copyStruct } from "./util.cp";

/// Truncates cell text or shrinks table width to a target limit with optional suffix and priority peaker.
/// Mirrors `tabled::settings::width::Truncate`.
pub struct Truncate {
    pub width: Measurement,
    pub suffix: []const u8 = "",
    pub suffix_limit: bool = false,
    pub suffix_color: Color? = null,
    pub priority: Peaker = Peaker.none(),

    pub static fn new(w: usize): Truncate {
        return Truncate {
            .width = Measurement.exact(w),
        };
    }

    pub static fn withMeasurement(m: Measurement): Truncate {
        return Truncate {
            .width = m,
        };
    }

    pub fn suffixStr(s: []const u8): Truncate {
        let copy = copyStruct(Truncate, _);
        copy.suffix = s;
        return copy;
    }

    pub fn suffixLimit(limit: bool): Truncate {
        let copy = copyStruct(Truncate, _);
        copy.suffix_limit = limit;
        return copy;
    }

    pub fn suffixColor(clr: Color): Truncate {
        let copy = copyStruct(Truncate, _);
        copy.suffix_color = clr;
        return copy;
    }

    pub fn setPriority(p: Peaker): Truncate {
        let copy = copyStruct(Truncate, _);
        copy.priority = p;
        return copy;
    }

    /// Truncates a single cell's content to at most `max_w` display columns.
    pub fn applyCell(alloc: std.mem.Allocator, records: *ResizableRecords, cfg: *const SpannedConfig, pos: Position): !void {
        const target_w = switch (_.width) {
            .Exact => |v| v,
            else => try _.width.measureWidth(alloc, records.asVecRecords(), cfg),
        };
        const pad = cfg.getPadding(pos);
        const pad_h = pad.left.size + pad.right.size;
        const content_w = if (target_w > pad_h) target_w - pad_h else 0;

        const orig = records.getText(pos);
        const sc: ANSIStr? = if (clr := _.suffix_color) clr.toAnsiStr() else null;
        const truncated = try truncateMultiline(alloc, orig, content_w, _.suffix, sc);
        defer { unsafe { alloc.free(truncated); } }
        try records.setCell(alloc, pos, truncated);
    }

    /// Truncates the entire table so its total rendered width is at most `_.width`.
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
        const current_total = dims.totalWidth(cfg);
        const target_total = _.width.resolve(current_total, dims.getWidths());

        if (current_total <= target_total) {
            return;
        }

        let col_widths = try unsafe { alloc.dupe(usize, dims.getWidths()) };
        defer { unsafe { alloc.free(col_widths); } }

        let min_widths = try unsafe { alloc.alloc(usize, n_cols) };
        defer { unsafe { alloc.free(min_widths); } }
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const pad = cfg.getPadding(Position.init(0, c));
            min_widths[c] = pad.left.size + pad.right.size;
        }

        let peaker = _.priority;
        const deficit = current_total - target_total;
        * = peaker.shrinkValues(col_widths, min_widths, deficit);

        const sc: ANSIStr? = if (clr := _.suffix_color) clr.toAnsiStr() else null;

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const pad = cfg.getPadding(pos);
                const pad_h = pad.left.size + pad.right.size;
                const avail = if (col_widths[c] > pad_h) col_widths[c] - pad_h else 0;
                const orig = records.getText(pos);
                if (records.getWidth(pos) > avail) {
                    const truncated = try truncateMultiline(alloc, orig, avail, _.suffix, sc);
                    defer { unsafe { alloc.free(truncated); } }
                    try records.setCell(alloc, pos, truncated);
                }
            }
        }

        try dims.setWidths(alloc, col_widths);
    }
}

/// Wraps cell text or shrinks table width by wrapping lines onto multiple rows.
/// Mirrors `tabled::settings::width::Wrap`.
pub struct Wrap {
    pub width: Measurement,
    pub keep_words: bool = false,
    pub priority: Peaker = Peaker.none(),

    pub static fn new(w: usize): Wrap {
        return Wrap {
            .width = Measurement.exact(w),
            .keep_words = false,
        };
    }

    pub static fn withMeasurement(m: Measurement): Wrap {
        return Wrap {
            .width = m,
            .keep_words = false,
        };
    }

    pub fn keepWords(on: bool): Wrap {
        let copy = copyStruct(Wrap, _);
        copy.keep_words = on;
        return copy;
    }

    pub fn setPriority(p: Peaker): Wrap {
        let copy = copyStruct(Wrap, _);
        copy.priority = p;
        return copy;
    }

    /// Wraps a single cell's content to at most `_.width` display columns.
    pub fn applyCell(alloc: std.mem.Allocator, records: *ResizableRecords, cfg: *const SpannedConfig, pos: Position): !void {
        const target_w = switch (_.width) {
            .Exact => |v| v,
            else => try _.width.measureWidth(alloc, records.asVecRecords(), cfg),
        };
        const pad = cfg.getPadding(pos);
        const pad_h = pad.left.size + pad.right.size;
        const content_w = if (target_w > pad_h) target_w - pad_h else 1;

        const orig = records.getText(pos);
        const wrapped = try wrapText(alloc, orig, content_w, _.keep_words);
        defer { unsafe { alloc.free(wrapped); } }
        try records.setCell(alloc, pos, wrapped);
    }

    /// Wraps columns across the entire table so its total rendered width is at most `_.width`.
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
        const current_total = dims.totalWidth(cfg);
        const target_total = _.width.resolve(current_total, dims.getWidths());

        if (current_total <= target_total) {
            return;
        }

        let col_widths = try unsafe { alloc.dupe(usize, dims.getWidths()) };
        defer { unsafe { alloc.free(col_widths); } }

        let min_widths = try unsafe { alloc.alloc(usize, n_cols) };
        defer { unsafe { alloc.free(min_widths); } }
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const pad = cfg.getPadding(Position.init(0, c));
            min_widths[c] = pad.left.size + pad.right.size + 1;
        }

        let peaker = _.priority;
        const deficit = current_total - target_total;
        * = peaker.shrinkValues(col_widths, min_widths, deficit);

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const pad = cfg.getPadding(pos);
                const pad_h = pad.left.size + pad.right.size;
                const avail = if (col_widths[c] > pad_h) col_widths[c] - pad_h else 1;
                const orig = records.getText(pos);
                if (records.getWidth(pos) > avail) {
                    const wrapped = try wrapText(alloc, orig, avail, _.keep_words);
                    defer { unsafe { alloc.free(wrapped); } }
                    try records.setCell(alloc, pos, wrapped);
                }
            }
        }

        // Re-estimate heights since wrapped cells now have more lines, while keeping target widths
        dims.clearHeight();
        try dims.setWidths(alloc, col_widths);
        try dims.estimate(alloc, records.asVecRecords(), cfg);
    }
}

/// Ensures table or column width is at least `_.width`, expanding columns according to `priority`.
/// Mirrors `tabled::settings::width::MinWidth`.
pub struct MinWidth {
    pub width: Measurement,
    pub fill: u21? = null,
    pub priority: Peaker = Peaker.none(),

    pub static fn new(w: usize): MinWidth {
        return MinWidth {
            .width = Measurement.exact(w),
        };
    }

    pub static fn withMeasurement(m: Measurement): MinWidth {
        return MinWidth {
            .width = m,
        };
    }

    pub fn fillWith(c: u21): MinWidth {
        let copy = copyStruct(MinWidth, _);
        copy.fill = c;
        return copy;
    }

    pub fn setPriority(p: Peaker): MinWidth {
        let copy = copyStruct(MinWidth, _);
        copy.priority = p;
        return copy;
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_cols = records.countColumns();
        if (n_cols == 0) return;

        if (f := _.fill) {
            try cfg.setJustification(alloc, Entity.global(), f);
        }

        try dims.reestimate(alloc, records.asVecRecords(), cfg);
        const current_total = dims.totalWidth(cfg);
        const target_total = _.width.resolve(current_total, dims.getWidths());

        if (current_total >= target_total) {
            return;
        }

        let col_widths = try unsafe { alloc.dupe(usize, dims.getWidths()) };
        defer { unsafe { alloc.free(col_widths); } }

        let peaker = _.priority;
        const extra = target_total - current_total;
        * = peaker.growValues(col_widths, extra);
        try dims.setWidths(alloc, col_widths);
    }

    pub fn applyColumn(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        dims: *CompleteDimension,
        col: usize,
    ): !void {
        const n_cols = records.countColumns();
        if (col >= n_cols) return;

        if (f := _.fill) {
            try cfg.setJustification(alloc, Entity.column(col), f);
        }

        try dims.estimate(alloc, records.asVecRecords(), cfg);
        let col_widths = try unsafe { alloc.dupe(usize, dims.getWidths()) };
        defer { unsafe { alloc.free(col_widths); } }

        const target = _.width.resolve(dims.totalWidth(cfg), col_widths);
        if (col_widths[col] < target) {
            col_widths[col] = target;
            try dims.setWidths(alloc, col_widths);
        }
    }
}

/// Equalizes all column widths to the same target width (`Max`, `Min`, or an exact value).
/// Mirrors `tabled::settings::width::Justify`.
pub struct Justify {
    pub width: Measurement,

    pub static fn new(w: usize): Justify {
        return Justify { .width = Measurement.exact(w) };
    }

    pub static fn max(): Justify {
        return Justify { .width = Measurement.max() };
    }

    pub static fn min(): Justify {
        return Justify { .width = Measurement.min() };
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_cols = records.countColumns();
        if (n_cols == 0) return;

        try dims.reestimate(alloc, records.asVecRecords(), cfg);
        const target = _.width.resolve(dims.totalWidth(cfg), dims.getWidths());

        let col_widths = try unsafe { alloc.alloc(usize, n_cols) };
        defer { unsafe { alloc.free(col_widths); } }
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            col_widths[c] = target;
        }
        try dims.setWidths(alloc, col_widths);
    }
}

/// Explicitly assigns a list of fixed column widths.
/// Mirrors `tabled::settings::width::WidthList`.
pub struct WidthList {
    pub widths: []const usize,

    pub static fn new(widths: []const usize): WidthList {
        return WidthList { .widths = widths };
    }

    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *const SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        const n_cols = records.countColumns();
        if (n_cols == 0) return;

        try dims.estimate(alloc, records.asVecRecords(), cfg);
        let col_widths = try unsafe { alloc.dupe(usize, dims.getWidths()) };
        defer { unsafe { alloc.free(col_widths); } }

        let c: usize = 0;
        while (c < n_cols && c < _.widths.len) {
            defer c += 1;
            col_widths[c] = _.widths[c];
        }
        try dims.setWidths(alloc, col_widths);
    }
}

/// Unified `Width` namespace & tagged union for ergonomic `table.with(Width.wrap(40))` usage.
/// Mirrors `tabled::settings::Width`.
pub enum WidthTag {
    Wrap,
    Truncate,
    Increase,
    Justify,
    List,
}

pub const Width = union(WidthTag) {
    Wrap: Wrap,
    Truncate: Truncate,
    Increase: MinWidth,
    Justify: Justify,
    List: WidthList,

    pub static fn wrap(w: usize): Width {
        return Width { .Wrap = Wrap.new(w) };
    }

    pub static fn wrapKeepWords(w: usize): Width {
        return Width { .Wrap = Wrap.new(w).keepWords(true) };
    }

    pub static fn truncate(w: usize): Width {
        return Width { .Truncate = Truncate.new(w) };
    }

    pub static fn truncateWithSuffix(w: usize, suffix: []const u8): Width {
        return Width { .Truncate = Truncate.new(w).suffixStr(suffix) };
    }

    pub static fn increase(w: usize): Width {
        return Width { .Increase = MinWidth.new(w) };
    }

    pub static fn minWidth(w: usize): Width {
        return Width { .Increase = MinWidth.new(w) };
    }

    pub static fn maxWidth(w: usize): Width {
        return Width { .Truncate = Truncate.new(w) };
    }

    pub static fn justify(w: usize): Width {
        return Width { .Justify = Justify.new(w) };
    }

    pub static fn justifyMax(): Width {
        return Width { .Justify = Justify.max() };
    }

    pub static fn justifyMin(): Width {
        return Width { .Justify = Justify.min() };
    }

    pub static fn list(widths: []const usize): Width {
        return Width { .List = WidthList.new(widths) };
    }

    /// Applies this width setting to the entire table.
    pub fn applyTable(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        switch (_) {
            .Wrap => |w| try w.applyTable(alloc, records, cfg, dims),
            .Truncate => |t| try t.applyTable(alloc, records, cfg, dims),
            .Increase => |m| try m.applyTable(alloc, records, cfg, dims),
            .Justify => |j| try j.applyTable(alloc, records, cfg, dims),
            .List => |l| try l.applyTable(alloc, records, cfg, dims),
        }
    }

    /// Applies this width setting to a single cell at `pos`.
    pub fn applyCell(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        dims: *CompleteDimension,
        pos: Position,
    ): !void {
        switch (_) {
            .Wrap => |w| try w.applyCell(alloc, records, cfg, pos),
            .Truncate => |t| try t.applyCell(alloc, records, cfg, pos),
            .Increase => |m| try m.applyColumn(alloc, records, cfg, dims, pos.col),
            .Justify => |j| try j.applyTable(alloc, records, cfg, dims),
            .List => |l| try l.applyTable(alloc, records, cfg, dims),
        }
    }
};
