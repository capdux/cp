// Ergonomic FluentTableBuilder, column-oriented ColumnBuilder, and read-only RecordsView.

const std = @import("std");
import { AlignmentHorizontal, AlignmentVertical, Entity, Position } from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { BorderColor, Color } from "./color.cp";
import { Builder } from "./builder.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Panel, Shadow } from "./layout_ext.cp";
import { CellOption, Modify } from "./layout_ops.cp";
import { Columns, Rows } from "./object.cp";
import { Style } from "./style.cp";
import { Table, TableOption } from "./tables.cp";
import { Width } from "./width.cp";

/// Column specification for `ColumnBuilder`.
pub struct ColumnSpec {
    pub header: []u8,
    pub cells: std.ArrayList([]u8) = .empty,
    pub align_h: AlignmentHorizontal? = null,
    pub color: Color? = null,
    pub max_width: usize? = null,

    pub static fn init(alloc: std.mem.Allocator, header: []const u8): !ColumnSpec {
        return ColumnSpec {
            .header = try alloc.dupe(u8, header),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.header);
        for (c of _.cells.items) alloc.free(c);
        _.cells.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, val: []const u8): !void {
        try _.cells.append(alloc, try alloc.dupe(u8, val));
    }
}

/// Column-oriented table builder where each column is populated with its own header,
/// alignment, color, and optional wrap width, then assembled into a `Table`.
pub struct ColumnBuilder {
    pub columns: std.ArrayList(ColumnSpec) = .empty,
    pub style: Style = Style.rounded(),
    pub header_color: Color? = null,
    pub default_empty: []const u8 = "",

    pub static fn init(): ColumnBuilder {
        return ColumnBuilder {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.columns.items) c.deinit(alloc);
        _.columns.deinit(alloc);
    }

    pub fn withStyle(*_, s: Style): *ColumnBuilder {
        _.style = s;
        return _;
    }

    pub fn withHeaderColor(*_, clr: Color): *ColumnBuilder {
        _.header_color = clr;
        return _;
    }

    pub fn addColumn(
        *_,
        alloc: std.mem.Allocator,
        header: []const u8,
        values: []const []const u8,
        align_h: AlignmentHorizontal?,
        clr: Color?,
    ): !*ColumnBuilder {
        let spec = try ColumnSpec.init(alloc, header);
        errdefer spec.deinit(alloc);
        spec.align_h = align_h;
        spec.color = clr;
        for (v of values) {
            try spec.push(alloc, v);
        }
        try _.columns.append(alloc, spec);
        return _;
    }

    /// Assembles all configured columns into a styled `Table`.
    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const n_cols = _.columns.items.len;
        if (n_cols == 0) return try Table.empty(alloc);

        let max_rows: usize = 0;
        for (col of _.columns.items) {
            if (col.cells.items.len > max_rows) max_rows = col.cells.items.len;
        }

        // Header row
        let hdr: std.ArrayList([]const u8) = .empty;
        defer hdr.deinit(alloc);
        for (col of _.columns.items) {
            try hdr.append(alloc, col.header);
        }
        * = try b.pushRecord(alloc, hdr.items);

        // Data rows
        let r: usize = 0;
        while (r < max_rows) {
            defer r += 1;
            let row: std.ArrayList([]const u8) = .empty;
            defer row.deinit(alloc);
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const col = &_.columns.items[c];
                const val = if (r < col.cells.items.len) col.cells.items[r] else _.default_empty;
                try row.append(alloc, val);
            }
            * = try b.pushRecord(alloc, row.items);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);

        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const col = &_.columns.items[c];
            if (ah := col.align_h) {
                try tbl.cfg.setAlignmentHorizontal(alloc, Entity.column(c), ah);
            }
            if (clr := col.color) {
                try clr.applyEntity(alloc, &tbl.cfg, Entity.column(c));
            }
        }
        if (hclr := _.header_color) {
            try hclr.applyEntity(alloc, &tbl.cfg, Entity.row(0));
        }

        return tbl;
    }
}

/// All-in-one fluent table builder configuring data, style, alignment, padding, margin,
/// title/footer panels, shadow, and max width in a single chain.
pub struct FluentTableBuilder {
    pub builder: Builder = Builder.new(),
    pub style: Style = Style.modern(),
    pub padding: Padding = Padding.default(),
    pub margin: Margin = Margin.zero(),
    pub align_h: AlignmentHorizontal? = null,
    pub header_color: Color? = null,
    pub border_color: BorderColor? = null,
    pub title: ([]const u8)? = null,
    pub footer: ([]const u8)? = null,
    pub max_width: usize? = null,
    pub shadow: Shadow? = null,

    pub static fn init(): FluentTableBuilder {
        return FluentTableBuilder {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.builder.deinit(alloc);
    }

    pub fn header(*_, alloc: std.mem.Allocator, cols: []const []const u8): !*FluentTableBuilder {
        * = try _.builder.setHeader(alloc, cols);
        return _;
    }

    pub fn row(*_, alloc: std.mem.Allocator, cols: []const []const u8): !*FluentTableBuilder {
        * = try _.builder.pushRecord(alloc, cols);
        return _;
    }

    pub fn setStyle(*_, s: Style): *FluentTableBuilder {
        _.style = s;
        return _;
    }

    pub fn setPadding(*_, p: Padding): *FluentTableBuilder {
        _.padding = p;
        return _;
    }

    pub fn setMargin(*_, m: Margin): *FluentTableBuilder {
        _.margin = m;
        return _;
    }

    pub fn setAlignment(*_, a: AlignmentHorizontal): *FluentTableBuilder {
        _.align_h = a;
        return _;
    }

    pub fn setHeaderColor(*_, c: Color): *FluentTableBuilder {
        _.header_color = c;
        return _;
    }

    pub fn setBorderColor(*_, bc: BorderColor): *FluentTableBuilder {
        _.border_color = bc;
        return _;
    }

    pub fn setTitle(*_, t: []const u8): *FluentTableBuilder {
        _.title = t;
        return _;
    }

    pub fn setFooter(*_, f: []const u8): *FluentTableBuilder {
        _.footer = f;
        return _;
    }

    pub fn setMaxWidth(*_, w: usize): *FluentTableBuilder {
        _.max_width = w;
        return _;
    }

    pub fn setShadow(*_, sh: Shadow): *FluentTableBuilder {
        _.shadow = sh;
        return _;
    }

    /// Builds the configured `Table`.
    pub fn build(alloc: std.mem.Allocator): !Table {
        let tbl = try _.builder.build(alloc);
        errdefer tbl.deinit(alloc);

        * = try tbl.withStyle(alloc, _.style);
        * = try tbl.withPadding(alloc, _.padding);
        * = try tbl.withMargin(alloc, _.margin);

        if (ah := _.align_h) {
            * = try tbl.withAlignment(alloc, Alignment.horizontal(ah));
        }
        if (bc := _.border_color) {
            * = try tbl.with(alloc, TableOption.borderColor(bc));
        }
        if (hc := _.header_color) {
            if (tbl.countRows() > 0) {
                try hc.applyEntity(alloc, &tbl.cfg, Entity.row(0));
            }
        }
        if (t := _.title) {
            * = try tbl.withPanel(alloc, Panel.header(t).alignHorizontal(.Center));
        }
        if (f := _.footer) {
            * = try tbl.withPanel(alloc, Panel.footer(f).alignHorizontal(.Right));
        }
        if (mw := _.max_width) {
            * = try tbl.withWidth(alloc, Width.wrapKeepWords(mw));
        }
        if (sh := _.shadow) {
            * = try tbl.withShadow(alloc, sh);
        }
        return tbl;
    }

    /// Builds and immediately renders to an owned UTF-8 string.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let tbl = try _.build(alloc);
        defer tbl.deinit(alloc);
        return try tbl.toString(alloc);
    }
}

/// Zero-copy read-only rectangular window view over a `ResizableRecords`.
pub struct RecordsView {
    pub source: *const ResizableRecords,
    pub row_offset: usize = 0,
    pub col_offset: usize = 0,
    pub row_limit: usize,
    pub col_limit: usize,

    pub static fn full(src: *const ResizableRecords): RecordsView {
        return RecordsView {
            .source = src,
            .row_offset = 0,
            .col_offset = 0,
            .row_limit = src.countRows(),
            .col_limit = src.countColumns(),
        };
    }

    pub static fn window(
        src: *const ResizableRecords,
        row_off: usize,
        col_off: usize,
        rows: usize,
        cols: usize,
    ): RecordsView {
        const max_r = if (row_off >= src.countRows()) 0 else src.countRows() - row_off;
        const max_c = if (col_off >= src.countColumns()) 0 else src.countColumns() - col_off;
        return RecordsView {
            .source = src,
            .row_offset = row_off,
            .col_offset = col_off,
            .row_limit = if (rows < max_r) rows else max_r,
            .col_limit = if (cols < max_c) cols else max_c,
        };
    }

    pub fn countRows(): usize {
        return _.row_limit;
    }

    pub fn countColumns(): usize {
        return _.col_limit;
    }

    pub fn getText(pos: Position): []const u8 {
        if (pos.row >= _.row_limit || pos.col >= _.col_limit) return "";
        return _.source.getText(Position.init(_.row_offset + pos.row, _.col_offset + pos.col));
    }

    /// Materializes this view into a standalone `Table`.
    pub fn toTable(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);
        let r: usize = 0;
        while (r < _.row_limit) {
            defer r += 1;
            let row_cells: std.ArrayList([]const u8) = .empty;
            defer row_cells.deinit(alloc);
            let c: usize = 0;
            while (c < _.col_limit) {
                defer c += 1;
                try row_cells.append(alloc, _.getText(Position.init(r, c)));
            }
            * = try b.pushRecord(alloc, row_cells.items);
        }
        return try b.build(alloc);
    }
}
