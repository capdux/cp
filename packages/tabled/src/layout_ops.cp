// Core table layout transformations: Modify, CellOption, Span, Merge, Rotate, Reverse, Remove, Disable, and Extract.
// Ported from `tabled/src/settings/{modify.rs, cell_option.rs, span/*, merge/mod.rs, rotate/mod.rs, reverse/mod.rs, disable/mod.rs, extract/mod.rs}`.

const std = @import("std");
import { copyStruct } from "./util.cp";
import {
    Entity,
    Position,
    SpannedConfig,
    VecRecords,
} from "../../papergrid/src/index.cp";
import { Alignment, Padding, PaddingColor } from "./alignment.cp";
import { BorderColor, Color } from "./color.cp";
import { AlignmentStrategy, Format, Justification, TabSize, TrimStrategy } from "./formatting.cp";
import { ColoredConfig, CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Height } from "./height.cp";
import { IndexRange, Object } from "./object.cp";
import { TableBorder } from "./style.cp";
import { Width } from "./width.cp";

/// Column or row span configuration for a cell.
/// Mirrors `tabled::settings::Span` (`Span::column`, `Span::row`).
pub enum SpanTag {
    Column,
    Row,
}

pub const Span = union(SpanTag) {
    Column: isize,
    Row: isize,

    pub static fn column(size: isize): Span {
        return Span { .Column = size };
    }

    pub static fn row(size: isize): Span {
        return Span { .Row = size };
    }

    /// Resolves a signed span value relative to `origin` and `total_size`.
    /// Negative spans extend backward (shifting the anchor), 0 clears the span,
    /// and positive spans extend forward.
    pub fn applyEntity(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        entity: Entity,
    ): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let it = entity.iter(n_rows, n_cols);
        while (pos := it.next()) {
            switch (_) {
                .Column => |sz| {
                    if (sz == 0) {
                        try cfg.setColumnSpan(alloc, pos, 1);
                    } else if (sz > 0) {
                        const usz: usize = @intCast(sz);
                        const clamped = if (pos.col + usz > n_cols) n_cols - pos.col else usz;
                        try cfg.setColumnSpan(alloc, pos, clamped);
                    } else {
                        const abs_sz: usize = @intCast(-sz);
                        const start_col = if (abs_sz > pos.col) 0 else pos.col - abs_sz;
                        const span_len = (pos.col - start_col) + 1;
                        try cfg.setColumnSpan(alloc, Position.init(pos.row, start_col), span_len);
                    }
                },
                .Row => |sz| {
                    if (sz == 0) {
                        try cfg.setRowSpan(alloc, pos, 1);
                    } else if (sz > 0) {
                        const usz: usize = @intCast(sz);
                        const clamped = if (pos.row + usz > n_rows) n_rows - pos.row else usz;
                        try cfg.setRowSpan(alloc, pos, clamped);
                    } else {
                        const abs_sz: usize = @intCast(-sz);
                        const start_row = if (abs_sz > pos.row) 0 else pos.row - abs_sz;
                        const span_len = (pos.row - start_row) + 1;
                        try cfg.setRowSpan(alloc, Position.init(start_row, pos.col), span_len);
                    }
                },
            }
        }
    }
};

/// Polymorphic cell-level option usable with `Modify.new(object).with(option)`.
/// Mirrors `tabled::settings::CellOption`.
pub enum CellOptionTag {
    Alignment,
    Padding,
    PaddingColor,
    Color,
    Border,
    BorderColor,
    Format,
    Width,
    Height,
    Span,
    TrimStrategy,
    AlignmentStrategy,
    Justification,
    TabSize,
}

pub const CellOption = union(CellOptionTag) {
    Alignment: Alignment,
    Padding: Padding,
    PaddingColor: PaddingColor,
    Color: Color,
    Border: TableBorder,
    BorderColor: BorderColor,
    Format: Format,
    Width: Width,
    Height: Height,
    Span: Span,
    TrimStrategy: TrimStrategy,
    AlignmentStrategy: AlignmentStrategy,
    Justification: Justification,
    TabSize: TabSize,

    pub static fn alignment(a: Alignment): CellOption {
        return CellOption { .Alignment = a };
    }

    pub static fn padding(p: Padding): CellOption {
        return CellOption { .Padding = p };
    }

    pub static fn paddingColor(pc: PaddingColor): CellOption {
        return CellOption { .PaddingColor = pc };
    }

    pub static fn color(c: Color): CellOption {
        return CellOption { .Color = c };
    }

    pub static fn border(b: TableBorder): CellOption {
        return CellOption { .Border = b };
    }

    pub static fn borderColor(bc: BorderColor): CellOption {
        return CellOption { .BorderColor = bc };
    }

    pub static fn format(f: Format): CellOption {
        return CellOption { .Format = f };
    }

    pub static fn width(w: Width): CellOption {
        return CellOption { .Width = w };
    }

    pub static fn height(h: Height): CellOption {
        return CellOption { .Height = h };
    }

    pub static fn span(s: Span): CellOption {
        return CellOption { .Span = s };
    }

    pub static fn trimStrategy(ts: TrimStrategy): CellOption {
        return CellOption { .TrimStrategy = ts };
    }

    pub static fn alignmentStrategy(as_val: AlignmentStrategy): CellOption {
        return CellOption { .AlignmentStrategy = as_val };
    }

    pub static fn justification(j: Justification): CellOption {
        return CellOption { .Justification = j };
    }

    pub static fn tabSize(ts: TabSize): CellOption {
        return CellOption { .TabSize = ts };
    }

    /// Applies this `CellOption` to a single `Entity`.
    pub fn applyEntity(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *ColoredConfig,
        dims: *CompleteDimension,
        entity: Entity,
    ): !void {
        switch (_) {
            .Alignment => |a| try a.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .Padding => |p| try p.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .PaddingColor => |pc| try pc.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .Color => |c| try c.applyEntity(alloc, cfg, entity),
            .Border => |b| {
                let it = entity.iter(records.countRows(), records.countColumns());
                while (pos := it.next()) {
                    try b.applyCell(alloc, cfg.asSpannedMut(), pos);
                }
            },
            .BorderColor => |bc| {
                let it = entity.iter(records.countRows(), records.countColumns());
                while (pos := it.next()) {
                    try bc.applyCell(alloc, cfg.asSpannedMut(), pos);
                }
            },
            .Format => |f| try f.applyEntity(alloc, records, entity),
            .Width => |w| {
                let it = entity.iter(records.countRows(), records.countColumns());
                while (pos := it.next()) {
                    try w.applyCell(alloc, records, cfg.asSpannedMut(), dims, pos);
                }
            },
            .Height => |h| {
                let it = entity.iter(records.countRows(), records.countColumns());
                while (pos := it.next()) {
                    try h.applyCell(alloc, records, cfg.asSpanned(), dims, pos);
                }
            },
            .Span => |s| try s.applyEntity(alloc, records, cfg.asSpannedMut(), entity),
            .TrimStrategy => |ts| try ts.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .AlignmentStrategy => |as_val| try as_val.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .Justification => |j| try j.applyEntity(alloc, cfg.asSpannedMut(), entity),
            .TabSize => |ts| {
                let it = entity.iter(records.countRows(), records.countColumns());
                while (pos := it.next()) {
                    try ts.applyCell(alloc, records, pos);
                }
            },
        }
    }
};

/// Applies a `CellOption` to every entity selected by an `Object`.
/// Mirrors `tabled::settings::Modify`.
pub struct Modify {
    pub target: Object,
    pub option: CellOption,

    pub static fn new(target: Object, option: CellOption): Modify {
        return Modify {
            .target = target,
            .option = option,
        };
    }

    pub fn apply(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *ColoredConfig,
        dims: *CompleteDimension,
    ): !void {
        let entities: std.ArrayList(Entity) = .empty;
        defer entities.deinit(alloc);
        try _.target.collectEntities(alloc, records.asVecRecords(), &entities);

        for (ent of entities.items) {
            try _.option.applyEntity(alloc, records, cfg, dims, ent);
        }
    }
}

/// Automatically merges adjacent duplicate cells horizontally or vertically via spans.
/// Mirrors `tabled::settings::Merge` (`Merge::horizontal`, `Merge::vertical`).
pub enum MergeDirection {
    Horizontal,
    Vertical,
}

pub struct Merge {
    pub direction: MergeDirection,
    pub range: IndexRange = IndexRange.full(),

    pub static fn horizontal(): Merge {
        return Merge { .direction = .Horizontal };
    }

    pub static fn vertical(): Merge {
        return Merge { .direction = .Vertical };
    }

    pub fn withRange(rng: IndexRange): Merge {
        let copy = copyStruct(Merge, _);
        copy.range = rng;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, cfg: *SpannedConfig): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        if (n_rows == 0 || n_cols == 0) return;

        switch (_.direction) {
            .Horizontal => {
                const rb = _.range.resolveBounds(n_rows);
                let r = rb.lo;
                while (r < rb.hi) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        const base_txt = records.getText(Position.init(r, c));
                        let run_len: usize = 1;
                        while (c + run_len < n_cols &&
                            std.mem.eql(u8, records.getText(Position.init(r, c + run_len)), base_txt))
                        {
                            run_len += 1;
                        }
                        if (run_len > 1) {
                            try cfg.setColumnSpan(alloc, Position.init(r, c), run_len);
                        }
                        c += run_len;
                    }
                }
            },
            .Vertical => {
                const cb = _.range.resolveBounds(n_cols);
                let c = cb.lo;
                while (c < cb.hi) {
                    defer c += 1;
                    let r: usize = 0;
                    while (r < n_rows) {
                        const base_txt = records.getText(Position.init(r, c));
                        let run_len: usize = 1;
                        while (r + run_len < n_rows &&
                            std.mem.eql(u8, records.getText(Position.init(r + run_len, c)), base_txt))
                        {
                            run_len += 1;
                        }
                        if (run_len > 1) {
                            try cfg.setRowSpan(alloc, Position.init(r, c), run_len);
                        }
                        r += run_len;
                    }
                }
            },
        }
    }
}

/// Rotates table records 90 degrees left/right or flips top/bottom.
/// Mirrors `tabled::settings::Rotate`.
pub enum Rotate {
    Left,
    Right,
    Top,
    Bottom,

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        switch (_) {
            .Left => try records.rotateLeft(alloc),
            .Right => try records.rotateRight(alloc),
            .Top => records.rotateTop(),
            .Bottom => records.rotateBottom(),
        }
        dims.clear();
    }
}

/// Reverses row order or column order (optionally constrained to a starting offset).
/// Mirrors `tabled::settings::Reverse`.
pub enum ReverseAxis {
    Rows,
    Columns,
}

pub struct Reverse {
    pub axis: ReverseAxis,
    pub start: usize = 0,

    pub static fn rows(start: usize): Reverse {
        return Reverse { .axis = .Rows, .start = start };
    }

    pub static fn columns(start: usize): Reverse {
        return Reverse { .axis = .Columns, .start = start };
    }

    pub fn apply(records: *ResizableRecords, dims: *CompleteDimension) {
        switch (_.axis) {
            .Rows => {
                const n = records.countRows();
                if (_.start + 1 >= n) return;
                let lo = _.start;
                let hi = n - 1;
                while (lo < hi) {
                    records.swapRow(lo, hi);
                    lo += 1;
                    hi -= 1;
                }
            },
            .Columns => {
                const n = records.countColumns();
                if (_.start + 1 >= n) return;
                let lo = _.start;
                let hi = n - 1;
                while (lo < hi) {
                    records.swapColumn(lo, hi);
                    lo += 1;
                    hi -= 1;
                }
            },
        }
        dims.clear();
    }
}

/// Removes rows or columns matched by an `Object` selector from the table.
/// Mirrors `tabled::settings::Remove`.
pub enum RemoveAxis {
    Row,
    Column,
}

pub struct Remove {
    pub axis: RemoveAxis,
    pub target: Object,

    pub static fn row(target: Object): Remove {
        return Remove { .axis = .Row, .target = target };
    }

    pub static fn column(target: Object): Remove {
        return Remove { .axis = .Column, .target = target };
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        switch (_.axis) {
            .Row => {
                let rows = try _.target.collectRows(alloc, records.asVecRecords());
                defer rows.deinit(alloc);
                // Sort descending so removing indices does not shift remaining indices
                std.mem.sort(usize, rows.items, std.mem.zeroes(void), descUsize);
                for (r of rows.items) {
                    records.removeRow(alloc, r);
                }
            },
            .Column => {
                let cols = try _.target.collectColumns(alloc, records.asVecRecords());
                defer cols.deinit(alloc);
                std.mem.sort(usize, cols.items, std.mem.zeroes(void), descUsize);
                for (c of cols.items) {
                    records.removeColumn(alloc, c);
                }
            },
        }
        dims.clear();
    }
}

fn descUsize(ctx: void, a: usize, b: usize): bool {
    * = ctx;
    return a > b;
}

/// Alias for `Remove` matching upstream `tabled::settings::Disable` (`Disable::row`, `Disable::column`).
pub struct Disable {
    pub inner: Remove,

    pub static fn row(target: Object): Disable {
        return Disable { .inner = Remove.row(target) };
    }

    pub static fn column(target: Object): Disable {
        return Disable { .inner = Remove.column(target) };
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        try _.inner.apply(alloc, records, dims);
    }
}

/// Extracts a rectangular sub-table `[rows] x [cols]`, discarding everything outside.
/// Mirrors `tabled::settings::Extract`.
pub struct Extract {
    pub rows: IndexRange = IndexRange.full(),
    pub cols: IndexRange = IndexRange.full(),

    pub static fn rowsOnly(r: IndexRange): Extract {
        return Extract { .rows = r, .cols = IndexRange.full() };
    }

    pub static fn columnsOnly(c: IndexRange): Extract {
        return Extract { .rows = IndexRange.full(), .cols = c };
    }

    pub static fn segment(r: IndexRange, c: IndexRange): Extract {
        return Extract { .rows = r, .cols = c };
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        const rb = _.rows.resolveBounds(records.countRows());
        const cb = _.cols.resolveBounds(records.countColumns());
        try records.extractRange(alloc, rb.lo, rb.hi, cb.lo, cb.hi);
        dims.clear();
    }
}
