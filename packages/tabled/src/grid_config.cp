// Grid configuration & dimension wrappers for `tabled`.
// Ported from `tabled/src/grid/config/{colored_config.rs, compact_config.rs, compact_multiline_config.rs, spanned_config.rs}`
// and `tabled/src/grid/dimension/{complete_dimension.rs, const_dimension.rs, static_dimension.rs, zero_dimension.rs, pool_table_dimension.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    ANSIBuf,
    ANSIStr,
    AlignmentHorizontal,
    AlignmentVertical,
    BorderAnsiBuf,
    BorderChar,
    BordersAnsiBuf,
    BordersAnsiStr,
    BordersChar,
    ColorsView,
    CompactConfig,
    CompactGridDimension,
    DimensionView,
    Entity,
    EntityColorMap,
    Formatting,
    GridShape,
    HorizontalLineChar,
    Indent,
    IterRecords,
    Offset,
    PeekableGridDimension,
    Position,
    SidesAnsiStr,
    SidesIndent,
    SidesOffset,
    SidesOptAnsiBuf,
    SpannedConfig,
    VecRecords,
    VerticalLineChar,
    getTextDimension,
} from "../../papergrid/src/index.cp";

/// Combines `papergrid.SpannedConfig` with an `EntityColorMap` for per-cell/row/column/global text coloring.
/// Mirrors `tabled::grid::config::ColoredConfig`.
pub struct ColoredConfig {
    pub spanned: SpannedConfig = SpannedConfig.init(),
    pub colors: EntityColorMap = EntityColorMap.init(),

    /// Creates a new `ColoredConfig` with default `SpannedConfig` and empty color map.
    pub static fn init(): ColoredConfig {
        return ColoredConfig {
            .spanned = SpannedConfig.init(),
            .colors = EntityColorMap.init(),
        };
    }

    /// Creates a `ColoredConfig` initialized from a `SpannedConfig`.
    pub static fn fromSpanned(spanned: SpannedConfig): ColoredConfig {
        return ColoredConfig {
            .spanned = spanned,
            .colors = EntityColorMap.init(),
        };
    }

    /// Releases both `spanned` and `colors` memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spanned.deinit(alloc);
        _.colors.deinit(alloc);
    }

    /// Returns a const pointer to the underlying `SpannedConfig`.
    pub fn asSpanned(*_): *const SpannedConfig {
        return &_.spanned;
    }

    /// Returns a mutable pointer to the underlying `SpannedConfig`.
    pub fn asSpannedMut(*_): *SpannedConfig {
        return &_.spanned;
    }

    /// Returns a `ColorsView` over the cell color map.
    pub fn colorsView(*_): ColorsView {
        return _.colors.view();
    }

    /// Sets an ANSI color for `entity` (`Global`, `Row`, `Column`, or `Cell`).
    pub fn setColor(*_, alloc: std.mem.Allocator, entity: Entity, color: ANSIBuf): !void {
        try _.colors.insert(alloc, entity, color);
    }

    /// Removes any color override for `entity`.
    pub fn removeColor(*_, alloc: std.mem.Allocator, entity: Entity) {
        _.colors.remove(alloc, entity);
    }

    /// Returns the resolved color for `pos`, if any.
    pub fn getColor(pos: Position): ANSIStr? {
        return _.colors.getColor(pos);
    }

    /// Returns `true` if no text colors are configured.
    pub fn isColorsEmpty(): bool {
        return _.colors.isEmpty();
    }

    // ---- Forwarding helpers to `SpannedConfig` ----

    pub fn setBorders(*_, borders: BordersChar) {
        _.spanned.setBorders(borders);
    }

    pub fn getBorders(): BordersChar {
        return _.spanned.getBorders();
    }

    pub fn removeBorders(*_) {
        _.spanned.removeBorders();
    }

    pub fn setBordersColor(*_, clrs: BordersAnsiBuf) {
        _.spanned.setBordersColor(clrs);
    }

    pub fn getBordersColor(): BordersAnsiBuf {
        return _.spanned.getColorBorders();
    }

    pub fn removeBordersColors(*_) {
        _.spanned.removeBordersColors();
    }

    pub fn setBorder(*_, alloc: std.mem.Allocator, pos: Position, border: BorderChar): !void {
        try _.spanned.setBorder(alloc, pos, border);
    }

    pub fn setBorderColor(*_, alloc: std.mem.Allocator, pos: Position, border: BorderAnsiBuf): !void {
        try _.spanned.setBorderColor(alloc, pos, border);
    }

    pub fn setPadding(*_, alloc: std.mem.Allocator, entity: Entity, pad: SidesIndent): !void {
        try _.spanned.setPadding(alloc, entity, pad);
    }

    pub fn getPadding(pos: Position): SidesIndent {
        return _.spanned.getPadding(pos);
    }

    pub fn setPaddingColor(*_, alloc: std.mem.Allocator, entity: Entity, pad_clr: SidesOptAnsiBuf): !void {
        try _.spanned.setPaddingColor(alloc, entity, pad_clr);
    }

    pub fn setMargin(*_, margin: SidesIndent) {
        _.spanned.setMargin(margin);
    }

    pub fn getMargin(): SidesIndent {
        return _.spanned.getMargin();
    }

    pub fn setMarginColor(*_, margin_clr: SidesOptAnsiBuf) {
        _.spanned.setMarginColor(margin_clr);
    }

    pub fn setMarginOffset(*_, offset: SidesOffset) {
        _.spanned.setMarginOffset(offset);
    }

    pub fn setAlignmentHorizontal(*_, alloc: std.mem.Allocator, entity: Entity, align_h: AlignmentHorizontal): !void {
        try _.spanned.setAlignmentHorizontal(alloc, entity, align_h);
    }

    pub fn setAlignmentVertical(*_, alloc: std.mem.Allocator, entity: Entity, align_v: AlignmentVertical): !void {
        try _.spanned.setAlignmentVertical(alloc, entity, align_v);
    }

    pub fn setColumnSpan(*_, alloc: std.mem.Allocator, pos: Position, span: usize): !void {
        try _.spanned.setColumnSpan(alloc, pos, span);
    }

    pub fn setRowSpan(*_, alloc: std.mem.Allocator, pos: Position, span: usize): !void {
        try _.spanned.setRowSpan(alloc, pos, span);
    }

    pub fn setTrimHorizontal(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.spanned.setTrimHorizontal(alloc, entity, on);
    }

    pub fn setTrimVertical(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.spanned.setTrimVertical(alloc, entity, on);
    }

    pub fn setLineAlignment(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.spanned.setLineAlignment(alloc, entity, on);
    }

    pub fn setJustification(*_, alloc: std.mem.Allocator, entity: Entity, c: u21): !void {
        try _.spanned.setJustification(alloc, entity, c);
    }

    pub fn setJustificationColor(*_, alloc: std.mem.Allocator, entity: Entity, c: ANSIBuf?): !void {
        try _.spanned.setJustificationColor(alloc, entity, c);
    }

    pub fn insertHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, line: HorizontalLineChar): !void {
        try _.spanned.insertHorizontalLine(alloc, row, line);
    }

    pub fn insertVerticalLine(*_, alloc: std.mem.Allocator, col: usize, line: VerticalLineChar): !void {
        try _.spanned.insertVerticalLine(alloc, col, line);
    }

    pub fn setHorizontalChar(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void {
        try _.spanned.setHorizontalChar(alloc, pos, offset, c);
    }

    pub fn setVerticalChar(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void {
        try _.spanned.setVerticalChar(alloc, pos, offset, c);
    }

    pub fn setHorizontalCharColor(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void {
        try _.spanned.setHorizontalCharColor(alloc, pos, offset, c);
    }

    pub fn setVerticalCharColor(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void {
        try _.spanned.setVerticalCharColor(alloc, pos, offset, c);
    }
}

/// Configuration for `CompactTable` supporting multi-line cells and vertical alignment.
/// Mirrors `tabled::grid::config::CompactMultilineConfig`.
pub struct CompactMultilineConfig {
    pub compact: CompactConfig = CompactConfig.init(),
    pub alignment_vertical: AlignmentVertical = .Top,
    pub formatting: Formatting = Formatting.default(),

    pub static fn init(): CompactMultilineConfig {
        return CompactMultilineConfig {};
    }

    pub static fn fromCompact(cfg: CompactConfig): CompactMultilineConfig {
        return CompactMultilineConfig {
            .compact = cfg,
        };
    }

    pub fn setBorders(*_, borders: BordersChar) {
        _.compact.setBordersMut(borders);
    }

    pub fn getBorders(): BordersChar {
        return _.compact.getBorders();
    }

    pub fn setBordersColor(*_, clrs: BordersAnsiStr) {
        _.compact.setBordersColorMut(clrs);
    }

    pub fn getBordersColor(): BordersAnsiStr {
        return _.compact.getBordersColor();
    }

    pub fn setPadding(*_, pad: SidesIndent) {
        _.compact.setPaddingMut(pad);
    }

    pub fn getPadding(): SidesIndent {
        return _.compact.getPadding();
    }

    pub fn setPaddingColor(*_, pad_clr: SidesAnsiStr) {
        _.compact.setPaddingColorMut(pad_clr);
    }

    pub fn getPaddingColor(): SidesAnsiStr {
        return _.compact.getPaddingColor();
    }

    pub fn setMargin(*_, margin: SidesIndent) {
        _.compact.setMarginMut(margin);
    }

    pub fn getMargin(): SidesIndent {
        return _.compact.getMargin();
    }

    pub fn setMarginColor(*_, margin_clr: SidesAnsiStr) {
        _.compact.setMarginColorMut(margin_clr);
    }

    pub fn getMarginColor(): SidesAnsiStr {
        return _.compact.getMarginColor();
    }

    pub fn setAlignmentHorizontal(*_, align_h: AlignmentHorizontal) {
        _.compact.setAlignmentHorizontalMut(align_h);
    }

    pub fn getAlignmentHorizontal(): AlignmentHorizontal {
        return _.compact.getAlignmentHorizontal();
    }

    pub fn setAlignmentVertical(*_, align_v: AlignmentVertical) {
        _.alignment_vertical = align_v;
    }

    pub fn getAlignmentVertical(): AlignmentVertical {
        return _.alignment_vertical;
    }

    pub fn setFormatting(*_, fmt: Formatting) {
        _.formatting = fmt;
    }

    pub fn getFormatting(): Formatting {
        return _.formatting;
    }

    /// Converts this `CompactMultilineConfig` into a `SpannedConfig`.
    pub fn toSpannedConfig(alloc: std.mem.Allocator): !SpannedConfig {
        let sc = try SpannedConfig.fromCompactConfig(alloc, _.compact);
        errdefer sc.deinit(alloc);
        try sc.setAlignmentVertical(alloc, Entity.global(), _.alignment_vertical);
        try sc.setTrimHorizontal(alloc, Entity.global(), _.formatting.horizontal_trim);
        try sc.setTrimVertical(alloc, Entity.global(), _.formatting.vertical_trim);
        try sc.setLineAlignment(alloc, Entity.global(), _.formatting.allow_lines_alignment);
        return sc;
    }
}

/// Complete dimension manager that caches estimated column widths and row heights
/// and allows explicit per-axis overrides (`setWidths`, `setHeights`, `clear`).
/// Mirrors `tabled::grid::dimension::CompleteDimension`.
pub struct CompleteDimension {
    pub width: ManagedVec<usize>? = null,
    pub height: ManagedVec<usize>? = null,
    pub has_width_override: bool = false,
    pub has_height_override: bool = false,

    pub static fn init(): CompleteDimension {
        return CompleteDimension {};
    }

    pub static fn default(): CompleteDimension {
        return CompleteDimension {};
    }

    fn ensureWidth(*_, alloc: std.mem.Allocator): *ManagedVec<usize> {
        if (_.width == null) {
            _.width = ManagedVec<usize>.init(alloc);
        }
        return &_.width.?;
    }

    fn ensureHeight(*_, alloc: std.mem.Allocator): *ManagedVec<usize> {
        if (_.height == null) {
            _.height = ManagedVec<usize>.init(alloc);
        }
        return &_.height.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.width != null) {
            _.width.?.deinit();
            _.width = null;
        }
        if (_.height != null) {
            _.height.?.deinit();
            _.height = null;
        }
    }

    /// Copies explicit width overrides.
    pub fn setWidths(*_, alloc: std.mem.Allocator, widths: []const usize): !void {
        const w = _.ensureWidth(alloc);
        w.clearRetainingCapacity();
        try w.appendSlice(widths);
        _.has_width_override = true;
    }

    /// Copies explicit height overrides.
    pub fn setHeights(*_, alloc: std.mem.Allocator, heights: []const usize): !void {
        const h = _.ensureHeight(alloc);
        h.clearRetainingCapacity();
        try h.appendSlice(heights);
        _.has_height_override = true;
    }

    /// Clears width overrides so the next `estimate` recomputes them.
    pub fn clearWidth(*_) {
        if (_.width != null) {
            _.width.?.clearRetainingCapacity();
        }
        _.has_width_override = false;
    }

    /// Clears height overrides so the next `estimate` recomputes them.
    pub fn clearHeight(*_) {
        if (_.height != null) {
            _.height.?.clearRetainingCapacity();
        }
        _.has_height_override = false;
    }

    /// Clears both width and height overrides.
    pub fn clear(*_) {
        _.clearWidth();
        _.clearHeight();
    }

    /// Estimates any non-overridden dimensions from `(records, cfg)`.
    pub fn estimate(*_, alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !void {
        if (_.has_width_override && _.has_height_override) {
            return;
        }
        if (!_.has_width_override && !_.has_height_override) {
            let pair = try PeekableGridDimension.calcDimension(alloc, records, cfg);
            defer pair.widths.deinit();
            defer pair.heights.deinit();
            const w = _.ensureWidth(alloc);
            w.clearRetainingCapacity();
            try w.appendSlice(pair.widths.items);
            const h = _.ensureHeight(alloc);
            h.clearRetainingCapacity();
            try h.appendSlice(pair.heights.items);
            return;
        }
        if (!_.has_width_override) {
            let pw = try PeekableGridDimension.calcWidth(alloc, records, cfg);
            defer pw.deinit();
            const w = _.ensureWidth(alloc);
            w.clearRetainingCapacity();
            try w.appendSlice(pw.items);
        }
        if (!_.has_height_override) {
            let ph = try PeekableGridDimension.calcHeight(alloc, records, cfg);
            defer ph.deinit();
            const h = _.ensureHeight(alloc);
            h.clearRetainingCapacity();
            try h.appendSlice(ph.items);
        }
    }

    /// Forces full re-estimation ignoring any cached values.
    pub fn reestimate(*_, alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !void {
        _.clear();
        try _.estimate(alloc, records, cfg);
    }

    pub fn getWidth(column: usize): usize {
        const ws = _.getWidths();
        if (column >= ws.len) return 0;
        return ws[column];
    }

    pub fn getHeight(row: usize): usize {
        const hs = _.getHeights();
        if (row >= hs.len) return 0;
        return hs[row];
    }

    pub fn getWidths(): []const usize {
        if (w := _.width) return w.items;
        return &.{};
    }

    pub fn getHeights(): []const usize {
        if (h := _.height) return h.items;
        return &.{};
    }

    pub fn view(): DimensionView {
        return DimensionView.init(_.getWidths(), _.getHeights());
    }

    /// Total width across all columns plus vertical borders.
    pub fn totalWidth(cfg: *const SpannedConfig): usize {
        const ws = _.getWidths();
        const count_cols = ws.len;
        let total: usize = 0;
        for (w of ws) {
            total += w;
        }
        total += cfg.countVertical(count_cols);
        const margin = cfg.getMargin();
        total += margin.left.size + margin.right.size;
        return total;
    }

    /// Total height across all rows plus horizontal borders.
    pub fn totalHeight(cfg: *const SpannedConfig): usize {
        const hs = _.getHeights();
        const count_rows = hs.len;
        let total: usize = 0;
        for (h of hs) {
            total += h;
        }
        total += cfg.countHorizontal(count_rows);
        const margin = cfg.getMargin();
        total += margin.top.size + margin.bottom.size;
        return total;
    }
}

/// Dimension with fixed constant width for every column and fixed constant height for every row.
/// Mirrors `tabled::grid::dimension::ConstDimension`.
pub struct ConstDimension {
    pub width: usize = 0,
    pub height: usize = 1,

    pub static fn init(width: usize, height: usize): ConstDimension {
        return ConstDimension { .width = width, .height = height };
    }

    pub fn getWidth(column: usize): usize {
        * = column;
        return _.width;
    }

    pub fn getHeight(row: usize): usize {
        * = row;
        return _.height;
    }
}

/// Dimension strategy tag for `StaticDimension`.
pub enum DimensionValueTag {
    Exact,
    List,
}

pub const DimensionValue = union(DimensionValueTag) {
    Exact: usize,
    List: ManagedVec<usize>,

    pub static fn exact(v: usize): DimensionValue {
        return DimensionValue { .Exact = v };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, items: []const usize): !DimensionValue {
        let list = ManagedVec<usize>.init(alloc);
        try list.appendSlice(items);
        return DimensionValue { .List = list };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        switch (_.*) {
            .List => |*l| l.deinit(),
            .Exact => {},
        }
    }

    pub fn get(index: usize): usize {
        switch (_) {
            .Exact => |v| return v,
            .List => |l| {
                if (index >= l.items.len) return 0;
                return l.items[index];
            },
        }
    }
};

/// Static dimension storing either a single constant or a per-index list for width and height.
/// Mirrors `tabled::grid::dimension::StaticDimension`.
pub struct TableStaticDimension {
    pub width: DimensionValue,
    pub height: DimensionValue,

    pub static fn exact(width: usize, height: usize): TableStaticDimension {
        return TableStaticDimension {
            .width = DimensionValue.exact(width),
            .height = DimensionValue.exact(height),
        };
    }

    pub static fn fromSlices(alloc: std.mem.Allocator, widths: []const usize, heights: []const usize): !TableStaticDimension {
        let w = try DimensionValue.fromSlice(alloc, widths);
        errdefer w.deinit(alloc);
        let h = try DimensionValue.fromSlice(alloc, heights);
        return TableStaticDimension {
            .width = w,
            .height = h,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
    }

    pub fn getWidth(column: usize): usize {
        return _.width.get(column);
    }

    pub fn getHeight(row: usize): usize {
        return _.height.get(row);
    }
}

/// Dimension that always reports 0 width and 0 height.
/// Mirrors `tabled::grid::dimension::ZeroDimension`.
pub struct ZeroDimension {
    pub static fn init(): ZeroDimension {
        return ZeroDimension {};
    }

    pub fn getWidth(column: usize): usize {
        * = column;
        return 0;
    }

    pub fn getHeight(row: usize): usize {
        * = row;
        return 0;
    }
}

/// Dimension sizing priority for `PoolTable` when distributing extra space across jagged rows.
/// Mirrors `tabled::grid::dimension::DimensionPriority`.
pub enum DimensionPriority {
    First,
    Last,
    List,
}

/// Dimension calculator for `PoolTable` where each row may have a different number of columns.
/// Mirrors `tabled::grid::dimension::PoolTableDimension`.
pub struct PoolTableDimension {
    pub width_priority: DimensionPriority = .First,
    pub height_priority: DimensionPriority = .First,
    pub row_widths: ManagedVec<[]usize>? = null,
    pub row_heights: ManagedVec<usize>? = null,
    pub total_width: usize = 0,

    pub static fn init(): PoolTableDimension {
        return PoolTableDimension {};
    }

    pub static fn withPriority(width_p: DimensionPriority, height_p: DimensionPriority): PoolTableDimension {
        return PoolTableDimension {
            .width_priority = width_p,
            .height_priority = height_p,
        };
    }

    fn ensureRowWidths(*_, alloc: std.mem.Allocator): *ManagedVec<[]usize> {
        if (_.row_widths == null) {
            _.row_widths = ManagedVec<[]usize>.init(alloc);
        }
        return &_.row_widths.?;
    }

    fn ensureRowHeights(*_, alloc: std.mem.Allocator): *ManagedVec<usize> {
        if (_.row_heights == null) {
            _.row_heights = ManagedVec<usize>.init(alloc);
        }
        return &_.row_heights.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.row_widths != null) {
            for (rw of _.row_widths.?.items) {
                unsafe { alloc.free(rw); }
            }
            _.row_widths.?.deinit();
            _.row_widths = null;
        }
        if (_.row_heights != null) {
            _.row_heights.?.deinit();
            _.row_heights = null;
        }
    }

    /// Computes widths for each cell in each jagged row, normalizing all rows to the maximum total width.
    pub fn estimateJagged(
        *_,
        alloc: std.mem.Allocator,
        rows: []const []const []const u8,
        pad_h: usize,
        pad_v: usize,
        has_vertical_sep: bool,
    ): !void {
        const rws = _.ensureRowWidths(alloc);
        for (rw of rws.items) unsafe { alloc.free(rw); }
        rws.clearRetainingCapacity();
        const rhs = _.ensureRowHeights(alloc);
        rhs.clearRetainingCapacity();
        _.total_width = 0;

        let max_total: usize = 0;

        for (row of rows) {
            let widths = ManagedVec<usize>.init(alloc);
            let row_h: usize = 1;
            let row_total: usize = 0;

            for (cell of row) {
                const dim = getTextDimension(cell);
                const cw = dim.max_width + pad_h;
                const ch = dim.count_lines + pad_v;
                try widths.push(cw);
                row_total += cw;
                if (ch > row_h) row_h = ch;
            }
            if (has_vertical_sep && row.len > 1) {
                row_total += row.len - 1;
            }
            if (row_total > max_total) {
                max_total = row_total;
            }
            try rws.push(try widths.toOwnedSlice());
            try rhs.push(row_h);
        }

        _.total_width = max_total;

        // Distribute remaining width on shorter rows according to `width_priority`
        let r: usize = 0;
        while (r < rws.items.len) {
            defer r += 1;
            let rw = rws.items[r];
            if (rw.len == 0) continue;

            let cur: usize = 0;
            for (w of rw) cur += w;
            if (has_vertical_sep && rw.len > 1) {
                cur += rw.len - 1;
            }

            if (cur < max_total) {
                const extra = max_total - cur;
                switch (_.width_priority) {
                    .First => {
                        rw[0] += extra;
                    },
                    .Last => {
                        rw[rw.len - 1] += extra;
                    },
                    .List => {
                        const base = extra / rw.len;
                        let rem = extra % rw.len;
                        let i: usize = 0;
                        while (i < rw.len) {
                            defer i += 1;
                            rw[i] += base;
                            if (rem > 0) {
                                rw[i] += 1;
                                rem -= 1;
                            }
                        }
                    },
                }
            }
        }
    }

    pub fn getCellWidth(row: usize, col: usize): usize {
        if (rws := _.row_widths) {
            if (row >= rws.items.len) return 0;
            if (col >= rws.items[row].len) return 0;
            return rws.items[row][col];
        }
        return 0;
    }

    pub fn getRowHeight(row: usize): usize {
        if (rhs := _.row_heights) {
            if (row >= rhs.items.len) return 0;
            return rhs.items[row];
        }
        return 0;
    }
}
