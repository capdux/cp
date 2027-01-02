// Primary table renderers: `Table`, `CompactTable`, `IterTable`, `ExtendedTable`,
// and the unified `TableOption` modifier pipeline.
// Ported from `tabled/src/tables/{mod.rs, table.rs, compact.rs, iter.rs, extended.rs}`
// and `tabled/src/settings/{table_option.rs, settings_list.rs}`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    ANSIBuf,
    ANSIStr,
    AlignmentHorizontal,
    AlignmentVertical,
    BordersAnsiStr,
    BordersChar,
    CompactConfig,
    CompactGrid,
    CompactGridDimension,
    DimensionView,
    Entity,
    GridShape,
    IterGrid,
    IterGridDimension,
    IterRecords,
    NoColors,
    PeekableGrid,
    Position,
    SidesAnsiStr,
    SidesIndent,
    SpannedConfig,
    VecRecords,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, MarginColor, Padding, PaddingColor, PaddingExpand } from "./alignment.cp";
import { BorderColor, Color, Colorization } from "./color.cp";
import { AlignmentStrategy, Charset, Format, Justification, TabSize, TrimStrategy } from "./formatting.cp";
import { ColoredConfig, CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Height } from "./height.cp";
import { Concat, Dup, Highlight, Panel, Shadow, Split } from "./layout_ext.cp";
import { Disable, Extract, Merge, Modify, Remove, Reverse, Rotate, Span } from "./layout_ops.cp";
import { Object } from "./object.cp";
import { BorderSpanCorrection, LineChar, LineText, RawStyle, Style } from "./style.cp";
import { BorderCorrection, ColumnNames, Layout, RowNames, Theme } from "./themes.cp";
import { escapeDebug, truncateLine } from "./util.cp";
import { Width } from "./width.cp";

/// Unified table-level option tagged union for `Table.with(alloc, opt)`.
/// Mirrors `tabled::settings::TableOption`.
pub enum TableOptionTag {
    Style,
    RawStyle,
    BorderSpanCorrection,
    BorderCorrection,
    Alignment,
    Padding,
    PaddingColor,
    PaddingExpand,
    Margin,
    MarginColor,
    Color,
    BorderColor,
    Colorization,
    Theme,
    Layout,
    LineChar,
    LineText,
    TrimStrategy,
    AlignmentStrategy,
    TabSize,
    Charset,
    Justification,
    Width,
    Height,
    Modify,
    Merge,
    Rotate,
    Reverse,
    Remove,
    Disable,
    Extract,
    Concat,
    Dup,
    Split,
    Highlight,
    Shadow,
    Panel,
}

pub const TableOption = union(TableOptionTag) {
    Style: Style,
    RawStyle: *const RawStyle,
    BorderSpanCorrection: void,
    BorderCorrection: BorderCorrection,
    Alignment: Alignment,
    Padding: Padding,
    PaddingColor: PaddingColor,
    PaddingExpand: PaddingExpand,
    Margin: Margin,
    MarginColor: MarginColor,
    Color: Color,
    BorderColor: BorderColor,
    Colorization: Colorization,
    Theme: Theme,
    Layout: Layout,
    LineChar: LineChar,
    LineText: LineText,
    TrimStrategy: TrimStrategy,
    AlignmentStrategy: AlignmentStrategy,
    TabSize: TabSize,
    Charset: Charset,
    Justification: Justification,
    Width: Width,
    Height: Height,
    Modify: Modify,
    Merge: Merge,
    Rotate: Rotate,
    Reverse: Reverse,
    Remove: Remove,
    Disable: Disable,
    Extract: Extract,
    Concat: Concat,
    Dup: Dup,
    Split: Split,
    Highlight: Highlight,
    Shadow: Shadow,
    Panel: Panel,

    pub static fn style(s: Style): TableOption { return TableOption { .Style = s }; }
    pub static fn rawStyle(rs: *const RawStyle): TableOption { return TableOption { .RawStyle = rs }; }
    pub static fn borderSpanCorrection(): TableOption { return TableOption { .BorderSpanCorrection = std.mem.zeroes(void) }; }
    pub static fn borderCorrection(bc: BorderCorrection): TableOption { return TableOption { .BorderCorrection = bc }; }
    pub static fn alignment(a: Alignment): TableOption { return TableOption { .Alignment = a }; }
    pub static fn padding(p: Padding): TableOption { return TableOption { .Padding = p }; }
    pub static fn paddingColor(pc: PaddingColor): TableOption { return TableOption { .PaddingColor = pc }; }
    pub static fn paddingExpand(pe: PaddingExpand): TableOption { return TableOption { .PaddingExpand = pe }; }
    pub static fn margin(m: Margin): TableOption { return TableOption { .Margin = m }; }
    pub static fn marginColor(mc: MarginColor): TableOption { return TableOption { .MarginColor = mc }; }
    pub static fn color(c: Color): TableOption { return TableOption { .Color = c }; }
    pub static fn borderColor(bc: BorderColor): TableOption { return TableOption { .BorderColor = bc }; }
    pub static fn colorization(cz: Colorization): TableOption { return TableOption { .Colorization = cz }; }
    pub static fn theme(t: Theme): TableOption { return TableOption { .Theme = t }; }
    pub static fn layout(l: Layout): TableOption { return TableOption { .Layout = l }; }
    pub static fn lineChar(lc: LineChar): TableOption { return TableOption { .LineChar = lc }; }
    pub static fn lineText(lt: LineText): TableOption { return TableOption { .LineText = lt }; }
    pub static fn trimStrategy(ts: TrimStrategy): TableOption { return TableOption { .TrimStrategy = ts }; }
    pub static fn alignmentStrategy(as_val: AlignmentStrategy): TableOption { return TableOption { .AlignmentStrategy = as_val }; }
    pub static fn tabSize(ts: TabSize): TableOption { return TableOption { .TabSize = ts }; }
    pub static fn charset(cs: Charset): TableOption { return TableOption { .Charset = cs }; }
    pub static fn justification(j: Justification): TableOption { return TableOption { .Justification = j }; }
    pub static fn width(w: Width): TableOption { return TableOption { .Width = w }; }
    pub static fn height(h: Height): TableOption { return TableOption { .Height = h }; }
    pub static fn modify(m: Modify): TableOption { return TableOption { .Modify = m }; }
    pub static fn merge(m: Merge): TableOption { return TableOption { .Merge = m }; }
    pub static fn rotate(r: Rotate): TableOption { return TableOption { .Rotate = r }; }
    pub static fn reverse(r: Reverse): TableOption { return TableOption { .Reverse = r }; }
    pub static fn remove(r: Remove): TableOption { return TableOption { .Remove = r }; }
    pub static fn disable(d: Disable): TableOption { return TableOption { .Disable = d }; }
    pub static fn extract(e: Extract): TableOption { return TableOption { .Extract = e }; }
    pub static fn concat(c: Concat): TableOption { return TableOption { .Concat = c }; }
    pub static fn dup(d: Dup): TableOption { return TableOption { .Dup = d }; }
    pub static fn split(s: Split): TableOption { return TableOption { .Split = s }; }
    pub static fn highlight(h: Highlight): TableOption { return TableOption { .Highlight = h }; }
    pub static fn shadow(s: Shadow): TableOption { return TableOption { .Shadow = s }; }
    pub static fn panel(p: Panel): TableOption { return TableOption { .Panel = p }; }
};

/// The primary full-featured pretty-printed table structure.
/// Combines `ResizableRecords`, `ColoredConfig` (wrapping `papergrid.SpannedConfig` + `EntityColorMap`),
/// and `CompleteDimension`, rendering via `papergrid.PeekableGrid`.
/// Mirrors `tabled::Table`.
pub struct Table {
    pub records: ResizableRecords = ResizableRecords.empty(),
    pub cfg: ColoredConfig = ColoredConfig.init(),
    pub dims: CompleteDimension = CompleteDimension.init(),

    /// Creates an empty `Table` with default ASCII style and 1-space horizontal padding.
    pub static fn empty(alloc: std.mem.Allocator): !Table {
        let tbl = Table {
            .records = ResizableRecords.empty(),
            .cfg = ColoredConfig.init(),
            .dims = CompleteDimension.init(),
        };
        errdefer tbl.deinit(alloc);
        try Style.ascii().apply(alloc, &tbl.cfg);
        try Padding.default().applyGlobal(alloc, tbl.cfg.asSpannedMut());
        return tbl;
    }

    /// Creates a `Table` from a 2D slice of string slices.
    pub static fn fromRows(alloc: std.mem.Allocator, rows: []const []const []const u8): !Table {
        let recs = try ResizableRecords.fromSlices(alloc, rows);
        errdefer recs.deinit(alloc);
        let tbl = Table {
            .records = recs,
            .cfg = ColoredConfig.init(),
            .dims = CompleteDimension.init(),
        };
        errdefer tbl.deinit(alloc);
        try Style.ascii().apply(alloc, &tbl.cfg);
        try Padding.default().applyGlobal(alloc, tbl.cfg.asSpannedMut());
        return tbl;
    }

    /// Creates a `Table` taking ownership of an existing `ResizableRecords`.
    pub static fn fromRecords(alloc: std.mem.Allocator, records: ResizableRecords): !Table {
        let tbl = Table {
            .records = records,
            .cfg = ColoredConfig.init(),
            .dims = CompleteDimension.init(),
        };
        errdefer tbl.deinit(alloc);
        try Style.ascii().apply(alloc, &tbl.cfg);
        try Padding.default().applyGlobal(alloc, tbl.cfg.asSpannedMut());
        return tbl;
    }

    /// Releases all memory owned by this table.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
        _.cfg.deinit(alloc);
        _.dims.deinit(alloc);
    }

    // ---- Queries ----

    pub fn countRows(): usize {
        return _.records.countRows();
    }

    pub fn countColumns(): usize {
        return _.records.countColumns();
    }

    pub fn isEmpty(): bool {
        return _.records.isEmpty();
    }

    pub fn getShape(): GridShape {
        return GridShape.init(_.countRows(), _.countColumns());
    }

    pub fn getRecords(*_): *const ResizableRecords {
        return &_.records;
    }

    pub fn getRecordsMut(*_): *ResizableRecords {
        return &_.records;
    }

    pub fn getConfig(*_): *const ColoredConfig {
        return &_.cfg;
    }

    pub fn getConfigMut(*_): *ColoredConfig {
        return &_.cfg;
    }

    /// Computes total rendered character width of the table.
    pub fn totalWidth(*_, alloc: std.mem.Allocator): !usize {
        try _.dims.estimate(alloc, _.records.asVecRecords(), _.cfg.asSpanned());
        return _.dims.totalWidth(_.cfg.asSpanned());
    }

    /// Computes total rendered line height of the table.
    pub fn totalHeight(*_, alloc: std.mem.Allocator): !usize {
        try _.dims.estimate(alloc, _.records.asVecRecords(), _.cfg.asSpanned());
        return _.dims.totalHeight(_.cfg.asSpanned());
    }

    // ---- Unified Modifier Pipeline ----

    /// Applies any `TableOption` to this table and returns `*_` for chaining.
    pub fn with(*_, alloc: std.mem.Allocator, option: TableOption): !*Table {
        switch (option) {
            .Style => |s| {
                try s.apply(alloc, &_.cfg);
                _.dims.clear();
            },
            .RawStyle => |rs| {
                try rs.apply(alloc, _.cfg.asSpannedMut());
                _.dims.clear();
            },
            .BorderSpanCorrection => {
                try BorderSpanCorrection.apply(alloc, _.cfg.asSpannedMut(), _.countRows(), _.countColumns());
            },
            .BorderCorrection => |bc| {
                try bc.apply(alloc, _.cfg.asSpannedMut(), _.countRows(), _.countColumns());
            },
            .Alignment => |a| {
                try a.applyGlobal(alloc, _.cfg.asSpannedMut());
            },
            .Padding => |p| {
                try p.applyGlobal(alloc, _.cfg.asSpannedMut());
                _.dims.clear();
            },
            .PaddingColor => |pc| {
                try pc.applyGlobal(alloc, _.cfg.asSpannedMut());
            },
            .PaddingExpand => |pe| {
                try pe.apply(alloc, _.cfg.asSpannedMut(), _.countRows(), _.countColumns());
                _.dims.clear();
            },
            .Margin => |m| {
                m.apply(_.cfg.asSpannedMut());
            },
            .MarginColor => |mc| {
                mc.apply(_.cfg.asSpannedMut());
            },
            .Color => |c| {
                try c.applyGlobal(alloc, &_.cfg);
            },
            .BorderColor => |bc| {
                bc.applyGlobal(_.cfg.asSpannedMut());
            },
            .Colorization => |cz| {
                try cz.apply(alloc, _.records.asVecRecords(), &_.cfg);
            },
            .Theme => |t| {
                try t.apply(alloc, _.records.asVecRecords(), &_.cfg);
                _.dims.clear();
            },
            .Layout => |l| {
                try l.apply(alloc, &_.records, _.cfg.asSpannedMut());
                _.dims.clear();
            },
            .LineChar => |lc| {
                try lc.apply(alloc, _.cfg.asSpannedMut());
            },
            .LineText => |lt| {
                try lt.apply(alloc, _.cfg.asSpannedMut());
            },
            .TrimStrategy => |ts| {
                try ts.applyGlobal(alloc, _.cfg.asSpannedMut());
            },
            .AlignmentStrategy => |as_val| {
                try as_val.applyGlobal(alloc, _.cfg.asSpannedMut());
            },
            .TabSize => |ts| {
                try ts.applyAll(alloc, &_.records);
                _.dims.clear();
            },
            .Charset => |cs| {
                try cs.applyAll(alloc, &_.records);
                _.dims.clear();
            },
            .Justification => |j| {
                try j.applyGlobal(alloc, _.cfg.asSpannedMut());
            },
            .Width => |w| {
                try w.applyTable(alloc, &_.records, _.cfg.asSpannedMut(), &_.dims);
            },
            .Height => |h| {
                try h.applyTable(alloc, &_.records, _.cfg.asSpanned(), &_.dims);
            },
            .Modify => |m| {
                try m.apply(alloc, &_.records, &_.cfg, &_.dims);
            },
            .Merge => |m| {
                try m.apply(alloc, &_.records, _.cfg.asSpannedMut());
                _.dims.clear();
            },
            .Rotate => |r| {
                try r.apply(alloc, &_.records, &_.dims);
            },
            .Reverse => |r| {
                r.apply(&_.records, &_.dims);
            },
            .Remove => |r| {
                try r.apply(alloc, &_.records, &_.dims);
            },
            .Disable => |d| {
                try d.apply(alloc, &_.records, &_.dims);
            },
            .Extract => |e| {
                try e.apply(alloc, &_.records, &_.dims);
            },
            .Concat => |c| {
                try c.apply(alloc, &_.records, &_.dims);
            },
            .Dup => |d| {
                try d.apply(alloc, &_.records, &_.dims);
            },
            .Split => |s| {
                try s.apply(alloc, &_.records, &_.dims);
            },
            .Highlight => |h| {
                try h.apply(alloc, _.records.asVecRecords(), _.cfg.asSpannedMut());
            },
            .Shadow => |s| {
                s.apply(_.cfg.asSpannedMut());
            },
            .Panel => |p| {
                try p.apply(alloc, &_.records, _.cfg.asSpannedMut(), &_.dims);
            },
        }
        return _;
    }

    /// Applies a slice of `TableOption`s in sequence.
    pub fn withAll(*_, alloc: std.mem.Allocator, options: []const TableOption): !*Table {
        for (opt of options) {
            * = try _.with(alloc, opt);
        }
        return _;
    }

    // ---- Ergonomic Direct Shorthands ----

    pub fn withStyle(*_, alloc: std.mem.Allocator, s: Style): !*Table {
        return try _.with(alloc, TableOption.style(s));
    }

    pub fn withModify(*_, alloc: std.mem.Allocator, m: Modify): !*Table {
        return try _.with(alloc, TableOption.modify(m));
    }

    pub fn withAlignment(*_, alloc: std.mem.Allocator, a: Alignment): !*Table {
        return try _.with(alloc, TableOption.alignment(a));
    }

    pub fn withPadding(*_, alloc: std.mem.Allocator, p: Padding): !*Table {
        return try _.with(alloc, TableOption.padding(p));
    }

    pub fn withMargin(*_, alloc: std.mem.Allocator, m: Margin): !*Table {
        return try _.with(alloc, TableOption.margin(m));
    }

    pub fn withWidth(*_, alloc: std.mem.Allocator, w: Width): !*Table {
        return try _.with(alloc, TableOption.width(w));
    }

    pub fn withHeight(*_, alloc: std.mem.Allocator, h: Height): !*Table {
        return try _.with(alloc, TableOption.height(h));
    }

    pub fn withPanel(*_, alloc: std.mem.Allocator, p: Panel): !*Table {
        return try _.with(alloc, TableOption.panel(p));
    }

    pub fn withShadow(*_, alloc: std.mem.Allocator, s: Shadow): !*Table {
        return try _.with(alloc, TableOption.shadow(s));
    }

    pub fn withHighlight(*_, alloc: std.mem.Allocator, h: Highlight): !*Table {
        return try _.with(alloc, TableOption.highlight(h));
    }

    pub fn withColor(*_, alloc: std.mem.Allocator, c: Color): !*Table {
        return try _.with(alloc, TableOption.color(c));
    }

    pub fn withTheme(*_, alloc: std.mem.Allocator, t: Theme): !*Table {
        return try _.with(alloc, TableOption.theme(t));
    }

    pub fn withColumnNames(*_, alloc: std.mem.Allocator, cn: ColumnNames): !*Table {
        try _.dims.estimate(alloc, _.records.asVecRecords(), _.cfg.asSpanned());
        try cn.apply(alloc, &_.records, _.cfg.asSpannedMut(), _.dims.getWidths());
        return _;
    }

    pub fn withRowNames(*_, alloc: std.mem.Allocator, rn: RowNames): !*Table {
        try _.dims.estimate(alloc, _.records.asVecRecords(), _.cfg.asSpanned());
        try rn.apply(alloc, &_.records, _.cfg.asSpannedMut(), _.dims.getHeights());
        return _;
    }

    // ---- Rendering ----

    /// Renders this `Table` into `out`.
    pub fn fmt(*_, alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        if (_.isEmpty()) return;
        try _.dims.estimate(alloc, _.records.asVecRecords(), _.cfg.asSpanned());
        let grid = PeekableGrid.init(
            _.records.asVecRecords(),
            _.cfg.asSpanned(),
            _.dims.view(),
            _.cfg.colorsView(),
        );
        try grid.build(alloc, out);
    }

    /// Renders this `Table` into a freshly allocated UTF-8 string.
    pub fn toString(*_, alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice();
    }
}

/// Lightweight, single-line compact table backed by `papergrid.CompactGrid` and `CompactConfig`.
/// Mirrors `tabled::tables::CompactTable`.
pub struct CompactTable {
    pub records: IterRecords,
    pub cfg: CompactConfig = CompactConfig.init(),
    pub width_override: ([]const usize)? = null,

    pub static fn fromRows(rows: []const []const []const u8): CompactTable {
        let cfg = CompactConfig.init();
        cfg.setBordersMut(Style.ascii().borders);
        cfg.setPaddingMut(Padding.default().sides);
        return CompactTable {
            .records = IterRecords.fromSlices(rows),
            .cfg = cfg,
        };
    }

    pub static fn fromIterRecords(recs: IterRecords): CompactTable {
        let cfg = CompactConfig.init();
        cfg.setBordersMut(Style.ascii().borders);
        cfg.setPaddingMut(Padding.default().sides);
        return CompactTable {
            .records = recs,
            .cfg = cfg,
        };
    }

    pub fn withStyle(*_, style: Style): *CompactTable {
        _.cfg.setBordersMut(style.borders);
        return _;
    }

    pub fn withPadding(*_, p: Padding): *CompactTable {
        _.cfg.setPaddingMut(p.sides);
        return _;
    }

    pub fn withPaddingColor(*_, pc: PaddingColor): *CompactTable {
        _.cfg.setPaddingColorMut(pc.toSidesAnsiStr());
        return _;
    }

    pub fn withMargin(*_, m: Margin): *CompactTable {
        _.cfg.setMarginMut(m.sides);
        return _;
    }

    pub fn withMarginColor(*_, mc: MarginColor): *CompactTable {
        _.cfg.setMarginColorMut(mc.toSidesAnsiStr());
        return _;
    }

    pub fn withAlignment(*_, align_h: AlignmentHorizontal): *CompactTable {
        _.cfg.setAlignmentHorizontalMut(align_h);
        return _;
    }

    pub fn withBorderColor(*_, bc: BorderColor): *CompactTable {
        _.cfg.setBordersColorMut(bc.toBordersAnsiStr());
        return _;
    }

    pub fn withWidths(*_, widths: []const usize): *CompactTable {
        _.width_override = widths;
        return _;
    }

    pub fn countRows(): usize {
        return _.records.countRows();
    }

    pub fn countColumns(): usize {
        return _.records.countColumns();
    }

    pub fn fmt(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        let dim = CompactGridDimension.init();
        defer dim.deinit(alloc);
        try dim.estimate(alloc, _.records, _.cfg);
        const view = if (wo := _.width_override)
            DimensionView.widthsOnly(wo)
        else
            dim.view();
        const grid = CompactGrid.init(_.records, _.cfg, view, NoColors.init().view());
        try grid.build(alloc, out);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice();
    }
}

/// Streaming/iterator-oriented table backed by `papergrid.IterGrid` with configurable `sniff` row count.
/// Mirrors `tabled::tables::IterTable`.
pub struct IterTable {
    pub records: IterRecords,
    pub cfg: SpannedConfig = SpannedConfig.init(),
    pub sniff_rows: usize = 1000,
    pub height_override: usize? = null,
    pub width_override: usize? = null,

    pub static fn fromRows(alloc: std.mem.Allocator, rows: []const []const []const u8): !IterTable {
        let it = IterTable {
            .records = IterRecords.fromSlices(rows),
            .cfg = SpannedConfig.init(),
        };
        errdefer it.deinit(alloc);
        try Style.ascii().applyToSpanned(alloc, &it.cfg);
        try Padding.default().applyGlobal(alloc, &it.cfg);
        return it;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.cfg.deinit(alloc);
    }

    pub fn sniff(*_, count: usize): *IterTable {
        _.sniff_rows = count;
        return _;
    }

    pub fn withStyle(*_, alloc: std.mem.Allocator, style: Style): !*IterTable {
        try style.applyToSpanned(alloc, &_.cfg);
        return _;
    }

    pub fn withPadding(*_, alloc: std.mem.Allocator, p: Padding): !*IterTable {
        try p.applyGlobal(alloc, &_.cfg);
        return _;
    }

    pub fn withHeight(*_, h: usize): *IterTable {
        _.height_override = h;
        return _;
    }

    pub fn withWidth(*_, w: usize): *IterTable {
        _.width_override = w;
        return _;
    }

    pub fn countRows(): usize {
        return _.records.countRows();
    }

    pub fn countColumns(): usize {
        return _.records.countColumns();
    }

    pub fn fmt(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        let dim = IterGridDimension.init();
        defer dim.deinit(alloc);
        try dim.estimate(alloc, _.records, &_.cfg);
        const grid = IterGrid.init(_.records, &_.cfg, dim.view(), NoColors.init().view());
        try grid.build(alloc, out);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice();
    }
}

/// Template callback type for `ExtendedTable` record headers (default: `-[ RECORD {i} ]-`).
pub type RecordTemplateFn = *const fn (alloc: std.mem.Allocator, index: usize) anyerror![]u8;

fn defaultRecordTemplate(alloc: std.mem.Allocator, index: usize): ![]u8 {
    return try std.fmt.allocPrint(alloc, "-[ RECORD {d} ]-", .{ index });
}

/// PostgreSQL expanded display (`\x`) vertical key-value card table.
/// Mirrors `tabled::tables::ExtendedTable`.
pub struct ExtendedTable {
    pub fields: ManagedVec<[]u8>? = null,
    pub records: ManagedVec<ManagedVec<[]u8> >? = null,
    pub template_fn: RecordTemplateFn = defaultRecordTemplate,

    fn ensureFields(*_, alloc: std.mem.Allocator): *ManagedVec<[]u8> {
        if (_.fields == null) {
            _.fields = ManagedVec<[]u8>.init(alloc);
        }
        return &_.fields.?;
    }

    fn ensureRecords(*_, alloc: std.mem.Allocator): *ManagedVec<ManagedVec<[]u8> > {
        if (_.records == null) {
            _.records = ManagedVec<ManagedVec<[]u8> >.init(alloc);
        }
        return &_.records.?;
    }

    pub static fn fromRows(alloc: std.mem.Allocator, rows: []const []const []const u8): !ExtendedTable {
        let et = ExtendedTable {};
        errdefer et.deinit(alloc);
        if (rows.len == 0) return et;

        const fs = et.ensureFields(alloc);
        for (h of rows[0]) {
            try fs.push(try escapeDebug(alloc, h));
        }

        const rs = et.ensureRecords(alloc);
        let r: usize = 1;
        while (r < rows.len) {
            defer r += 1;
            let rec = ManagedVec<[]u8>.init(alloc);
            errdefer {
                for (s of rec.items) unsafe { alloc.free(s); }
                rec.deinit();
            }
            for (cell of rows[r]) {
                try rec.push(try escapeDebug(alloc, cell));
            }
            try rs.push(rec);
        }

        return et;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.fields != null) {
            for (f of _.fields.?.items) unsafe { alloc.free(f); }
            _.fields.?.deinit();
            _.fields = null;
        }
        if (_.records != null) {
            for (*rec of _.records.?.items) {
                for (c of rec.items) unsafe { alloc.free(c); }
                rec.deinit();
            }
            _.records.?.deinit();
            _.records = null;
        }
    }

    pub fn template(*_, f: RecordTemplateFn): *ExtendedTable {
        _.template_fn = f;
        return _;
    }

    /// Truncates the `ExtendedTable` to at most `max_width` display columns.
    /// Returns `false` if `max_width` is too small to fit the header template.
    pub fn truncate(*_, alloc: std.mem.Allocator, max_width: usize, suffix: []const u8): !bool {
        if (max_width < 14) return false;
        const suffix_w = getLineWidth(suffix);
        if (max_width <= suffix_w) return false;

        let fields_max_w: usize = 0;
        if (fs := _.fields) {
            for (f of fs.items) {
                const w = getLineWidth(f);
                if (w > fields_max_w) fields_max_w = w;
            }
        }

        // Value area starts after `<field> | ` (fields_max_w + 3)
        if (max_width <= fields_max_w + 3) {
            const field_avail = if (max_width > 3) max_width - 3 else 0;
            if (_.fields != null) {
                let i: usize = 0;
                while (i < _.fields.?.items.len) {
                    defer i += 1;
                    const cut = try truncateLine(alloc, _.fields.?.items[i], field_avail, suffix, null);
                    unsafe { alloc.free(_.fields.?.items[i]); }
                    _.fields.?.items[i] = cut;
                }
            }
            return true;
        }

        const val_avail = max_width - fields_max_w - 3;
        if (_.records != null) {
            for (*rec of _.records.?.items) {
                let j: usize = 0;
                while (j < rec.items.len) {
                    defer j += 1;
                    if (getLineWidth(rec.items[j]) > val_avail) {
                        const cut = try truncateLine(alloc, rec.items[j], val_avail, suffix, null);
                        unsafe { alloc.free(rec.items[j]); }
                        rec.items[j] = cut;
                    }
                }
            }
        }
        return true;
    }

    pub fn fmt(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        const rec_items: []const ManagedVec<[]u8> = if (rs := _.records) rs.items else &.{};
        if (rec_items.len == 0) return;
        const field_items: []const []u8 = if (fs := _.fields) fs.items else &.{};

        let max_field_w: usize = 0;
        for (f of field_items) {
            const w = getLineWidth(f);
            if (w > max_field_w) max_field_w = w;
        }

        let max_val_w: usize = 0;
        for (rec of rec_items) {
            for (v of rec.items) {
                const w = getLineWidth(v);
                if (w > max_val_w) max_val_w = w;
            }
        }

        let ri: usize = 0;
        while (ri < rec_items.len) {
            defer ri += 1;
            if (ri > 0) {
                try out.appendByte('\n');
            }
            const header = try _.template_fn(alloc, ri);
            defer { unsafe { alloc.free(header); } }
            const hw = getLineWidth(header);

            // Header line: `-[ RECORD i ]-+-------`
            try out.appendSlice(header);
            const left_col_w = max_field_w + 1; // field + space before '|'
            if (hw < left_col_w) {
                try repeatCharBuf(out, '-', left_col_w - hw);
                try out.appendByte('+');
                try repeatCharBuf(out, '-', max_val_w + 1);
            } else if (hw == left_col_w) {
                try out.appendByte('+');
                try repeatCharBuf(out, '-', max_val_w + 1);
            } else {
                const total_w = left_col_w + 1 + max_val_w + 1;
                if (hw < total_w) {
                    try repeatCharBuf(out, '-', total_w - hw);
                }
            }

            const rec = rec_items[ri];
            let fi: usize = 0;
            while (fi < field_items.len) {
                defer fi += 1;
                try out.appendByte('\n');
                const fname = field_items[fi];
                const fw = getLineWidth(fname);
                try out.appendSlice(fname);
                try repeatCharBuf(out, ' ', max_field_w - fw);
                try out.appendSlice(" | ");
                if (fi < rec.items.len) {
                    try out.appendSlice(rec.items[fi]);
                }
            }
        }
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try _.fmt(alloc, &out);
        return try out.toOwnedSlice();
    }
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch 0;
    let i: usize = 0;
    while (i < n) {
        defer i += 1;
        if (len > 0) {
            try out.appendSlice(buf[0..len]);
        } else {
            try out.appendByte('?');
        }
    }
}
