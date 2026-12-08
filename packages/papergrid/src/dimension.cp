// Grid dimension estimation (`Dimension`, `StaticDimension`, `CompactGridDimension`,
// `IterGridDimension`, `PeekableGridDimension`).
// Ported from `papergrid/src/dimension/{mod.rs, compact.rs, iterable.rs, peekable.rs}`.

const std = @import("std");
import { CompactConfig } from "./config_compact.cp";
import { SpannedConfig } from "./config_spanned.cp";
import { Position } from "./config_types.cp";
import { IterRecords, VecRecords } from "./records.cp";
import { countLines, getTextDimension, getTextWidth } from "./util.cp";

/// Read-only view of column widths and row heights (`Dimension` trait equivalent).
pub struct DimensionView {
    pub widths: []const usize,
    pub heights: []const usize,
    pub default_height: usize = 1,

    pub static fn init(widths: []const usize, heights: []const usize): DimensionView {
        return DimensionView {
            widths: widths,
            heights: heights,
            default_height: 1,
        };
    }

    pub static fn widthsOnly(widths: []const usize): DimensionView {
        return DimensionView {
            widths: widths,
            heights: &.{},
            default_height: 1,
        };
    }

    pub fn getWidth(column: usize): usize {
        if (column < _.widths.len) {
            return _.widths[column];
        }
        return 0;
    }

    pub fn getHeight(row: usize): usize {
        if (row < _.heights.len) {
            return _.heights[row];
        }
        return _.default_height;
    }
}

/// Static dimension with user-provided column widths and row heights.
pub struct StaticDimension {
    pub width: std.ArrayList(usize) = .empty,
    pub height: std.ArrayList(usize) = .empty,

    pub static fn init(alloc: std.mem.Allocator, widths: []const usize, heights: []const usize): !StaticDimension {
        let d = StaticDimension {};
        errdefer d.deinit(alloc);
        try d.width.appendSlice(alloc, widths);
        try d.height.appendSlice(alloc, heights);
        return d;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
    }

    pub fn getWidth(column: usize): usize {
        return _.width.items[column];
    }

    pub fn getHeight(row: usize): usize {
        return _.height.items[row];
    }

    pub fn view(): DimensionView {
        return DimensionView.init(_.width.items, _.height.items);
    }
}

/// Dimension pair returned by `dimension()` helpers.
pub struct DimensionPair {
    pub widths: std.ArrayList(usize) = .empty,
    pub heights: std.ArrayList(usize) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.widths.deinit(alloc);
        _.heights.deinit(alloc);
    }
}

// ============================================================================
// CompactGridDimension
// ============================================================================

/// Dimension estimator for `CompactGrid` (single-line rows, exact column widths).
/// Mirrors `papergrid::dimension::compact::CompactGridDimension`.
pub struct CompactGridDimension {
    pub width: std.ArrayList(usize) = .empty,

    pub static fn init(): CompactGridDimension {
        return CompactGridDimension {};
    }

    pub static fn default(): CompactGridDimension {
        return CompactGridDimension {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.width.deinit(alloc);
    }

    pub fn getWidth(column: usize): usize {
        return _.width.items[column];
    }

    pub fn getHeight(row: usize): usize {
        * = row;
        return 1;
    }

    pub fn view(): DimensionView {
        return DimensionView.widthsOnly(_.width.items);
    }

    /// Estimates column widths from `IterRecords` and `CompactConfig`.
    pub fn estimate(*_, alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !void {
        _.width.deinit(alloc);
        _.width = try CompactGridDimension.calcWidth(alloc, records, cfg);
    }

    /// Estimates column widths from `VecRecords` and `CompactConfig`.
    pub fn estimateVec(*_, alloc: std.mem.Allocator, records: *const VecRecords, cfg: CompactConfig): !void {
        _.width.deinit(alloc);
        let widths: std.ArrayList(usize) = .empty;
        errdefer widths.deinit(alloc);
        const cols = records.countColumns();
        try widths.appendNTimes(alloc, 0, cols);

        const pad = cfg.getPadding();
        const pad_w = pad.left.size + pad.right.size;

        let r: usize = 0;
        while (r < records.countRows()) {
            defer r += 1;
            let c: usize = 0;
            while (c < cols) {
                defer c += 1;
                const w = records.getWidth(Position.init(r, c)) + pad_w;
                if (w > widths.items[c]) {
                    widths.items[c] = w;
                }
            }
        }
        _.width = widths;
    }

    /// Calculates row heights for `CompactConfig`.
    pub static fn calcHeight(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !std.ArrayList(usize) {
        let heights: std.ArrayList(usize) = .empty;
        errdefer heights.deinit(alloc);

        const pad = cfg.getPadding();
        const pad_h = pad.top.size + pad.bottom.size;

        for (row of records.rows) {
            let row_height: usize = 0;
            for (cell of row) {
                const n_lines = countLines(cell);
                const h = (if (n_lines > 1) n_lines else 1) + pad_h;
                if (h > row_height) {
                    row_height = h;
                }
            }
            try heights.append(alloc, row_height);
        }

        return heights;
    }

    /// Calculates column widths for `CompactConfig`.
    pub static fn calcWidth(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !std.ArrayList(usize) {
        let widths: std.ArrayList(usize) = .empty;
        errdefer widths.deinit(alloc);
        try widths.appendNTimes(alloc, 0, records.countColumns());

        const pad = cfg.getPadding();
        const pad_w = pad.left.size + pad.right.size;

        for (row of records.rows) {
            let col: usize = 0;
            while (col < row.len) {
                defer col += 1;
                if (col < widths.items.len) {
                    const w = getTextWidth(row[col]) + pad_w;
                    if (w > widths.items[col]) {
                        widths.items[col] = w;
                    }
                }
            }
        }

        return widths;
    }

    /// Calculates both widths and heights in a single pass.
    pub static fn calcDimension(alloc: std.mem.Allocator, records: IterRecords, cfg: CompactConfig): !DimensionPair {
        let widths: std.ArrayList(usize) = .empty;
        errdefer widths.deinit(alloc);
        let heights: std.ArrayList(usize) = .empty;
        errdefer heights.deinit(alloc);

        try widths.appendNTimes(alloc, 0, records.countColumns());

        const pad = cfg.getPadding();
        const pad_w = pad.left.size + pad.right.size;
        const pad_h = pad.top.size + pad.bottom.size;

        for (row of records.rows) {
            let row_height: usize = 0;
            let col: usize = 0;
            while (col < row.len) {
                defer col += 1;
                const n_lines = countLines(row[col]);
                const h = (if (n_lines > 1) n_lines else 1) + pad_h;
                const w = getTextWidth(row[col]) + pad_w;
                if (h > row_height) {
                    row_height = h;
                }
                if (col < widths.items.len && w > widths.items[col]) {
                    widths.items[col] = w;
                }
            }
            try heights.append(alloc, row_height);
        }

        return DimensionPair {
            widths: widths,
            heights: heights,
        };
    }
}

// ============================================================================
// Shared Span Adjustment Helpers
// ============================================================================

struct SpanEntry {
    pub pos: Position,
    pub span: usize,
    pub size: usize,
}

fn spanOrderByPos(ctx: void, a: SpanEntry, b: SpanEntry): bool {
    * = ctx;
    const ord = a.pos.order(b.pos);
    if (ord != .eq) {
        return ord == .lt;
    }
    if (a.span != b.span) {
        return a.span < b.span;
    }
    return a.size < b.size;
}

fn spanOrderBySpanThenPos(ctx: void, a: SpanEntry, b: SpanEntry): bool {
    * = ctx;
    if (a.span != b.span) {
        return a.span < b.span;
    }
    return a.pos.order(b.pos) == .lt;
}

fn incRange(list: []usize, size: usize, start: usize, end: usize) {
    if (list.len == 0 || end <= start || end > list.len) {
        return;
    }
    const span = end - start;
    const one = size / span;
    const rest = size - span * one;

    let i: usize = start;
    while (i < end) {
        if (i == start) {
            list[i] += one + rest;
        } else {
            list[i] += one;
        }
        i += 1;
    }
}

fn countHorizontalBordersInSpan(cfg: *const SpannedConfig, len: usize, start: usize, end: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasHorizontal(i, len)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn countVerticalBordersInSpan(cfg: *const SpannedConfig, len: usize, start: usize, end: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasVertical(i, len)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn sumSliceRange(list: []const usize, start: usize, end: usize): usize {
    let total: usize = 0;
    let i: usize = start;
    while (i < end && i < list.len) {
        total += list[i];
        i += 1;
    }
    return total;
}

fn adjustRowRange(cfg: *const SpannedConfig, max_span_height: usize, len: usize, start: usize, end: usize, heights: []usize) {
    const clamped_end = if (end > heights.len) heights.len else end;
    if (clamped_end <= start) {
        return;
    }
    const borders = countHorizontalBordersInSpan(cfg, len, start, clamped_end);
    const range_h = borders + sumSliceRange(heights, start, clamped_end);
    if (range_h >= max_span_height) {
        return;
    }
    incRange(heights, max_span_height - range_h, start, clamped_end);
}

fn adjustColumnRange(cfg: *const SpannedConfig, max_span_width: usize, len: usize, start: usize, end: usize, widths: []usize) {
    const clamped_end = if (end > widths.len) widths.len else end;
    if (clamped_end <= start) {
        return;
    }
    const borders = countVerticalBordersInSpan(cfg, len, start, clamped_end);
    const range_w = borders + sumSliceRange(widths, start, clamped_end);
    if (range_w >= max_span_width) {
        return;
    }
    incRange(widths, max_span_width - range_w, start, clamped_end);
}

fn adjustHspans(cfg: *const SpannedConfig, len: usize, spans: []SpanEntry, heights: []usize) {
    if (spans.len == 0) {
        return;
    }
    std.mem.sortUnstable(SpanEntry, spans, {}, spanOrderByPos);
    for (entry of spans) {
        adjustRowRange(cfg, entry.size, len, entry.pos.row, entry.pos.row + entry.span, heights);
    }
}

fn adjustVspans(cfg: *const SpannedConfig, len: usize, spans: []SpanEntry, widths: []usize) {
    if (spans.len == 0) {
        return;
    }
    std.mem.sortUnstable(SpanEntry, spans, {}, spanOrderBySpanThenPos);
    for (entry of spans) {
        adjustColumnRange(cfg, entry.size, len, entry.pos.col, entry.pos.col + entry.span, widths);
    }
}

// ============================================================================
// IterGridDimension
// ============================================================================

/// Exact column/row dimension estimator for `IterRecords` + `SpannedConfig`.
/// Mirrors `papergrid::dimension::iterable::IterGridDimension`.
pub struct IterGridDimension {
    pub width: std.ArrayList(usize) = .empty,
    pub height: std.ArrayList(usize) = .empty,

    pub static fn init(): IterGridDimension {
        return IterGridDimension {};
    }

    pub static fn default(): IterGridDimension {
        return IterGridDimension {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
    }

    pub fn getWidth(column: usize): usize {
        return _.width.items[column];
    }

    pub fn getHeight(row: usize): usize {
        return _.height.items[row];
    }

    pub fn view(): DimensionView {
        return DimensionView.init(_.width.items, _.height.items);
    }

    /// Estimates column widths and row heights for `records` and `cfg`.
    pub fn estimate(*_, alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !void {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
        const pair = try buildIterDimensions(alloc, records, cfg);
        _.width = pair.widths;
        _.height = pair.heights;
    }

    /// Computes only row heights.
    pub static fn calcHeight(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
        if (cfg.hasRowSpans()) {
            return try buildIterHeightSpanned(alloc, records, cfg);
        }
        return try buildIterHeightBasic(alloc, records, cfg);
    }

    /// Computes only column widths.
    pub static fn calcWidth(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
        if (cfg.hasColumnSpans()) {
            return try buildIterWidthSpanned(alloc, records, cfg);
        }
        return try buildIterWidthBasic(alloc, records, cfg);
    }

    /// Computes total table width (sum of column widths + vertical borders).
    pub static fn widthTotal(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !usize {
        let widths = try IterGridDimension.calcWidth(alloc, records, cfg);
        defer widths.deinit(alloc);
        let total: usize = 0;
        for (w of widths.items) {
            total += w;
        }
        return total + cfg.countVertical(widths.items.len);
    }

    /// Computes total table height (sum of row heights + horizontal borders).
    pub static fn heightTotal(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !usize {
        let heights = try IterGridDimension.calcHeight(alloc, records, cfg);
        defer heights.deinit(alloc);
        let total: usize = 0;
        for (h of heights.items) {
            total += h;
        }
        return total + cfg.countHorizontal(heights.items.len);
    }
}

fn buildIterDimensions(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !DimensionPair {
    if (cfg.hasRowSpans() || cfg.hasColumnSpans()) {
        return try buildIterDimensionsSpanned(alloc, records, cfg);
    }
    return try buildIterDimensionsBasic(alloc, records, cfg);
}

fn buildIterDimensionsBasic(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !DimensionPair {
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);

    try widths.appendNTimes(alloc, 0, count_columns);
    if (hint := records.hintCountRows()) {
        try heights.ensureTotalCapacity(alloc, hint);
    }

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const dim = getTextDimension(cols[col]);
            const pad = cfg.getPadding(Position.init(row, col));
            const w = dim.max_width + pad.left.size + pad.right.size;
            const h = dim.count_lines + pad.top.size + pad.bottom.size;

            if (col < widths.items.len && w > widths.items[col]) {
                widths.items[col] = w;
            }
            if (h > row_height) {
                row_height = h;
            }
        }
        try heights.append(alloc, row_height);
    }

    return DimensionPair { widths: widths, heights: heights };
}

fn buildIterDimensionsSpanned(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !DimensionPair {
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);

    try widths.appendNTimes(alloc, 0, count_columns);
    if (hint := records.hintCountRows()) {
        try heights.ensureTotalCapacity(alloc, hint);
    }

    let vspans: std.ArrayList(SpanEntry) = .empty;
    defer vspans.deinit(alloc);
    let hspans: std.ArrayList(SpanEntry) = .empty;
    defer hspans.deinit(alloc);

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }

            const dim = getTextDimension(cols[col]);
            const pad = cfg.getPadding(pos);
            const w = dim.max_width + pad.left.size + pad.right.size;
            const h = dim.count_lines + pad.top.size + pad.bottom.size;

            if (cspan := cfg.getColumnSpan(pos)) {
                if (cspan > 1) {
                    try vspans.append(alloc, SpanEntry { pos: pos, span: cspan, size: w });
                } else if (col < widths.items.len && w > widths.items[col]) {
                    widths.items[col] = w;
                }
            } else {
                if (col < widths.items.len && w > widths.items[col]) {
                    widths.items[col] = w;
                }
            }

            if (rspan := cfg.getRowSpan(pos)) {
                if (rspan > 1) {
                    try hspans.append(alloc, SpanEntry { pos: pos, span: rspan, size: h });
                } else if (h > row_height) {
                    row_height = h;
                }
            } else {
                if (h > row_height) {
                    row_height = h;
                }
            }
        }
        try heights.append(alloc, row_height);
    }

    adjustVspans(cfg, count_columns, vspans.items, widths.items);
    adjustHspans(cfg, heights.items.len, hspans.items, heights.items);

    return DimensionPair { widths: widths, heights: heights };
}

fn buildIterHeightBasic(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const pos = Position.init(row, col);
            const pad = cfg.getPadding(pos);
            const n_lines = countLines(cols[col]);
            const h = (if (n_lines > 1) n_lines else 1) + pad.top.size + pad.bottom.size;
            if (h > row_height) {
                row_height = h;
            }
        }
        try heights.append(alloc, row_height);
    }

    return heights;
}

fn buildIterHeightSpanned(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);
    let hspans: std.ArrayList(SpanEntry) = .empty;
    defer hspans.deinit(alloc);

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }
            const pad = cfg.getPadding(pos);
            const n_lines = countLines(cols[col]);
            const h = (if (n_lines > 1) n_lines else 1) + pad.top.size + pad.bottom.size;
            if (rspan := cfg.getRowSpan(pos)) {
                if (rspan > 1) {
                    try hspans.append(alloc, SpanEntry { pos: pos, span: rspan, size: h });
                } else if (h > row_height) {
                    row_height = h;
                }
            } else {
                if (h > row_height) {
                    row_height = h;
                }
            }
        }
        try heights.append(alloc, row_height);
    }

    adjustHspans(cfg, heights.items.len, hspans.items, heights.items);
    return heights;
}

fn buildIterWidthBasic(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    try widths.appendNTimes(alloc, 0, count_columns);

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const pos = Position.init(row, col);
            const pad = cfg.getPadding(pos);
            const w = getTextWidth(cols[col]) + pad.left.size + pad.right.size;
            if (col < widths.items.len && w > widths.items[col]) {
                widths.items[col] = w;
            }
        }
    }

    return widths;
}

fn buildIterWidthSpanned(alloc: std.mem.Allocator, records: IterRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    try widths.appendNTimes(alloc, 0, count_columns);

    let vspans: std.ArrayList(SpanEntry) = .empty;
    defer vspans.deinit(alloc);

    let row: usize = 0;
    while (row < records.rows.len) {
        defer row += 1;
        const cols = records.rows[row];
        let col: usize = 0;
        while (col < cols.len) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }
            const pad = cfg.getPadding(pos);
            const w = getTextWidth(cols[col]) + pad.left.size + pad.right.size;
            if (cspan := cfg.getColumnSpan(pos)) {
                if (cspan > 1) {
                    try vspans.append(alloc, SpanEntry { pos: pos, span: cspan, size: w });
                } else if (col < widths.items.len && w > widths.items[col]) {
                    widths.items[col] = w;
                }
            } else {
                if (col < widths.items.len && w > widths.items[col]) {
                    widths.items[col] = w;
                }
            }
        }
    }

    adjustVspans(cfg, count_columns, vspans.items, widths.items);
    return widths;
}

// ============================================================================
// PeekableGridDimension
// ============================================================================

/// Specialized dimension estimator for `VecRecords` (reuses pre-cached `Text` widths & line counts).
/// Mirrors `papergrid::dimension::peekable::PeekableGridDimension`.
pub struct PeekableGridDimension {
    pub width: std.ArrayList(usize) = .empty,
    pub height: std.ArrayList(usize) = .empty,

    pub static fn init(): PeekableGridDimension {
        return PeekableGridDimension {};
    }

    pub static fn default(): PeekableGridDimension {
        return PeekableGridDimension {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
    }

    pub fn getWidth(column: usize): usize {
        return _.width.items[column];
    }

    pub fn getHeight(row: usize): usize {
        return _.height.items[row];
    }

    pub fn view(): DimensionView {
        return DimensionView.init(_.width.items, _.height.items);
    }

    /// Estimates column widths and row heights from `VecRecords` and `SpannedConfig`.
    pub fn estimate(*_, alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !void {
        _.width.deinit(alloc);
        _.height.deinit(alloc);
        const pair = try buildPeekableDimensions(alloc, records, cfg);
        _.width = pair.widths;
        _.height = pair.heights;
    }

    pub static fn calcHeight(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
        if (cfg.hasColumnSpans() || cfg.hasRowSpans()) {
            return try buildPeekableHeightSpanned(alloc, records, cfg);
        }
        return try buildPeekableHeightBasic(alloc, records, cfg);
    }

    pub static fn calcWidth(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
        if (cfg.hasColumnSpans() || cfg.hasRowSpans()) {
            return try buildPeekableWidthSpanned(alloc, records, cfg);
        }
        return try buildPeekableWidthBasic(alloc, records, cfg);
    }

    pub static fn calcDimension(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !DimensionPair {
        return try buildPeekableDimensions(alloc, records, cfg);
    }
}

fn buildPeekableDimensions(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !DimensionPair {
    if (cfg.hasColumnSpans() || cfg.hasRowSpans()) {
        return try buildPeekableDimensionsSpanned(alloc, records, cfg);
    }
    return try buildPeekableDimensionsBasic(alloc, records, cfg);
}

fn buildPeekableDimensionsBasic(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !DimensionPair {
    const count_columns = records.countColumns();
    const count_rows = records.countRows();

    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);

    try widths.appendNTimes(alloc, 0, count_columns);
    try heights.ensureTotalCapacity(alloc, count_rows);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            const pad = cfg.getPadding(pos);
            const w = records.getWidth(pos) + pad.left.size + pad.right.size;
            const h = records.countLines(pos) + pad.top.size + pad.bottom.size;

            if (w > widths.items[col]) {
                widths.items[col] = w;
            }
            if (h > row_height) {
                row_height = h;
            }
        }
        try heights.append(alloc, row_height);
    }

    return DimensionPair { widths: widths, heights: heights };
}

fn buildPeekableDimensionsSpanned(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !DimensionPair {
    const count_columns = records.countColumns();
    const count_rows = records.countRows();

    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);

    try widths.appendNTimes(alloc, 0, count_columns);
    try heights.ensureTotalCapacity(alloc, count_rows);

    let vspans: std.ArrayList(SpanEntry) = .empty;
    defer vspans.deinit(alloc);
    let hspans: std.ArrayList(SpanEntry) = .empty;
    defer hspans.deinit(alloc);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }

            const pad = cfg.getPadding(pos);
            const w = records.getWidth(pos) + pad.left.size + pad.right.size;
            const h = records.countLines(pos) + pad.top.size + pad.bottom.size;

            if (cspan := cfg.getColumnSpan(pos)) {
                if (cspan > 1) {
                    try vspans.append(alloc, SpanEntry { pos: pos, span: cspan, size: w });
                } else if (w > widths.items[col]) {
                    widths.items[col] = w;
                }
            } else {
                if (w > widths.items[col]) {
                    widths.items[col] = w;
                }
            }

            if (rspan := cfg.getRowSpan(pos)) {
                if (rspan > 1) {
                    try hspans.append(alloc, SpanEntry { pos: pos, span: rspan, size: h });
                } else if (h > row_height) {
                    row_height = h;
                }
            } else {
                if (h > row_height) {
                    row_height = h;
                }
            }
        }
        try heights.append(alloc, row_height);
    }

    adjustVspans(cfg, count_columns, vspans.items, widths.items);
    adjustHspans(cfg, heights.items.len, hspans.items, heights.items);

    return DimensionPair { widths: widths, heights: heights };
}

fn buildPeekableHeightBasic(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_rows = records.countRows();
    const count_columns = records.countColumns();
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);
    try heights.ensureTotalCapacity(alloc, count_rows);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            const pad = cfg.getPadding(pos);
            const h = records.countLines(pos) + pad.top.size + pad.bottom.size;
            if (h > row_height) {
                row_height = h;
            }
        }
        try heights.append(alloc, row_height);
    }

    return heights;
}

fn buildPeekableHeightSpanned(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_rows = records.countRows();
    const count_columns = records.countColumns();
    let heights: std.ArrayList(usize) = .empty;
    errdefer heights.deinit(alloc);
    try heights.ensureTotalCapacity(alloc, count_rows);

    let hspans: std.ArrayList(SpanEntry) = .empty;
    defer hspans.deinit(alloc);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let row_height: usize = 0;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }
            const pad = cfg.getPadding(pos);
            const h = records.countLines(pos) + pad.top.size + pad.bottom.size;
            if (rspan := cfg.getRowSpan(pos)) {
                if (rspan > 1) {
                    try hspans.append(alloc, SpanEntry { pos: pos, span: rspan, size: h });
                } else if (h > row_height) {
                    row_height = h;
                }
            } else {
                if (h > row_height) {
                    row_height = h;
                }
            }
        }
        try heights.append(alloc, row_height);
    }

    adjustHspans(cfg, heights.items.len, hspans.items, heights.items);
    return heights;
}

fn buildPeekableWidthBasic(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_rows = records.countRows();
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    try widths.appendNTimes(alloc, 0, count_columns);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            const pad = cfg.getPadding(pos);
            const w = records.getWidth(pos) + pad.left.size + pad.right.size;
            if (w > widths.items[col]) {
                widths.items[col] = w;
            }
        }
    }

    return widths;
}

fn buildPeekableWidthSpanned(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *const SpannedConfig): !std.ArrayList(usize) {
    const count_rows = records.countRows();
    const count_columns = records.countColumns();
    let widths: std.ArrayList(usize) = .empty;
    errdefer widths.deinit(alloc);
    try widths.appendNTimes(alloc, 0, count_columns);

    let vspans: std.ArrayList(SpanEntry) = .empty;
    defer vspans.deinit(alloc);

    let row: usize = 0;
    while (row < count_rows) {
        defer row += 1;
        let col: usize = 0;
        while (col < count_columns) {
            defer col += 1;
            const pos = Position.init(row, col);
            if (!cfg.isCellVisible(pos)) {
                continue;
            }
            const pad = cfg.getPadding(pos);
            const w = records.getWidth(pos) + pad.left.size + pad.right.size;
            if (cspan := cfg.getColumnSpan(pos)) {
                if (cspan > 1) {
                    try vspans.append(alloc, SpanEntry { pos: pos, span: cspan, size: w });
                } else if (w > widths.items[col]) {
                    widths.items[col] = w;
                }
            } else {
                if (w > widths.items[col]) {
                    widths.items[col] = w;
                }
            }
        }
    }

    adjustVspans(cfg, count_columns, vspans.items, widths.items);
    return widths;
}
