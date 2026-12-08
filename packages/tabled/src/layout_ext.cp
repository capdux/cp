// Extended layout operations: Concat, Dup, Split, Highlight, Shadow, and Panel.
// Ported from `tabled/src/settings/{concat/mod.rs, duplicate/mod.rs, split/mod.rs, highlight/mod.rs, shadow/mod.rs, panel/*}`.

const std = @import("std");
import { copyStruct } from "./util.cp";
import {
    ANSIBuf,
    AlignmentHorizontal,
    AlignmentVertical,
    BorderAnsiBuf,
    BorderChar,
    Entity,
    GridShape,
    Indent,
    Offset,
    Position,
    SidesIndent,
    SidesOffset,
    SidesOptAnsiBuf,
    SpannedConfig,
    VecRecords,
} from "../../papergrid/src/index.cp";
import { BorderColor, Color } from "./color.cp";
import { ColoredConfig, CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Object } from "./object.cp";
import { TableBorder } from "./style.cp";

/// Concatenation direction for `Concat`.
pub enum ConcatDirection {
    Horizontal,
    Vertical,
}

/// Concatenates another table's records horizontally or vertically onto the current table.
/// Mirrors `tabled::settings::Concat`.
pub struct Concat {
    pub direction: ConcatDirection,
    pub other: *const ResizableRecords,
    pub default_cell: []const u8 = "",

    pub static fn horizontal(other: *const ResizableRecords): Concat {
        return Concat {
            .direction = .Horizontal,
            .other = other,
            .default_cell = "",
        };
    }

    pub static fn vertical(other: *const ResizableRecords): Concat {
        return Concat {
            .direction = .Vertical,
            .other = other,
            .default_cell = "",
        };
    }

    pub fn defaultCell(cell_text: []const u8): Concat {
        let copy = copyStruct(Concat, _);
        copy.default_cell = cell_text;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        switch (_.direction) {
            .Horizontal => try records.concatHorizontal(alloc, _.other, _.default_cell),
            .Vertical => try records.concatVertical(alloc, _.other, _.default_cell),
        }
        dims.clear();
    }
}

/// Duplicates cell contents from `src` positions into `dst` positions.
/// Mirrors `tabled::settings::Dup`.
pub struct Dup {
    pub dst: Object,
    pub src: Object,

    pub static fn new(dst: Object, src: Object): Dup {
        return Dup {
            .dst = dst,
            .src = src,
        };
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        let src_pos = try _.src.collectPositions(alloc, records.asVecRecords());
        defer src_pos.deinit(alloc);
        let dst_pos = try _.dst.collectPositions(alloc, records.asVecRecords());
        defer dst_pos.deinit(alloc);

        if (src_pos.items.len == 0 || dst_pos.items.len == 0) return;

        // Copy source strings first to avoid aliasing when src and dst overlap
        let copied: std.ArrayList([]u8) = .empty;
        defer {
            for (s of copied.items) alloc.free(s);
            copied.deinit(alloc);
        }
        for (sp of src_pos.items) {
            try copied.append(alloc, try alloc.dupe(u8, records.getText(sp)));
        }

        let i: usize = 0;
        while (i < dst_pos.items.len) {
            defer i += 1;
            const src_txt = copied.items[i % copied.items.len];
            try records.setCell(alloc, dst_pos.items[i], src_txt);
        }
        dims.clear();
    }
}

/// Split behavior when rearranging chunks of rows or columns.
/// Mirrors `tabled::settings::split::DisplayBehavior`.
pub enum SplitBehavior {
    Concat,
    Zip,
    Retain,
    Clean,
}

/// Axis for `Split`.
pub enum SplitAxis {
    Column,
    Row,
}

/// Splits a wide or tall table into chunks of size `index` along rows or columns
/// and recombines them according to `behavior`.
/// Mirrors `tabled::settings::Split`.
pub struct Split {
    pub axis: SplitAxis,
    pub index: usize,
    pub behavior: SplitBehavior = .Concat,

    pub static fn column(index: usize): Split {
        return Split {
            .axis = .Column,
            .index = index,
            .behavior = .Concat,
        };
    }

    pub static fn row(index: usize): Split {
        return Split {
            .axis = .Row,
            .index = index,
            .behavior = .Concat,
        };
    }

    pub fn concat(): Split {
        let copy = copyStruct(Split, _);
        copy.behavior = .Concat;
        return copy;
    }

    pub fn zip(): Split {
        let copy = copyStruct(Split, _);
        copy.behavior = .Zip;
        return copy;
    }

    pub fn retain(): Split {
        let copy = copyStruct(Split, _);
        copy.behavior = .Retain;
        return copy;
    }

    pub fn clean(): Split {
        let copy = copyStruct(Split, _);
        copy.behavior = .Clean;
        return copy;
    }

    pub fn apply(alloc: std.mem.Allocator, records: *ResizableRecords, dims: *CompleteDimension): !void {
        if (_.index == 0) return;
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        if (n_rows == 0 || n_cols == 0) return;

        switch (_.axis) {
            .Column => {
                if (_.index >= n_cols) return;
                let out = ResizableRecords.empty();
                errdefer out.deinit(alloc);

                const num_chunks = (n_cols + _.index - 1) / _.index;
                switch (_.behavior) {
                    .Concat, .Clean => {
                        let ch: usize = 0;
                        while (ch < num_chunks) {
                            defer ch += 1;
                            const c_start = ch * _.index;
                            let r: usize = 0;
                            while (r < n_rows) {
                                defer r += 1;
                                let row_cells: std.ArrayList([]const u8) = .empty;
                                defer row_cells.deinit(alloc);
                                let k: usize = 0;
                                while (k < _.index) {
                                    defer k += 1;
                                    const c = c_start + k;
                                    const txt = if (c < n_cols) records.getText(Position.init(r, c)) else "";
                                    try row_cells.append(alloc, txt);
                                }
                                try out.pushRow(alloc, row_cells.items);
                            }
                        }
                    },
                    .Zip => {
                        let r: usize = 0;
                        while (r < n_rows) {
                            defer r += 1;
                            let ch: usize = 0;
                            while (ch < num_chunks) {
                                defer ch += 1;
                                const c_start = ch * _.index;
                                let row_cells: std.ArrayList([]const u8) = .empty;
                                defer row_cells.deinit(alloc);
                                let k: usize = 0;
                                while (k < _.index) {
                                    defer k += 1;
                                    const c = c_start + k;
                                    const txt = if (c < n_cols) records.getText(Position.init(r, c)) else "";
                                    try row_cells.append(alloc, txt);
                                }
                                try out.pushRow(alloc, row_cells.items);
                            }
                        }
                    },
                    .Retain => {
                        try records.extractRange(alloc, 0, n_rows, 0, _.index);
                        dims.clear();
                        return;
                    },
                }

                records.deinit(alloc);
                records.* = out;
                dims.clear();
            },
            .Row => {
                if (_.index >= n_rows) return;
                let out = ResizableRecords.empty();
                errdefer out.deinit(alloc);

                const num_chunks = (n_rows + _.index - 1) / _.index;
                switch (_.behavior) {
                    .Concat, .Clean => {
                        let r_in: usize = 0;
                        while (r_in < _.index) {
                            defer r_in += 1;
                            let row_cells: std.ArrayList([]const u8) = .empty;
                            defer row_cells.deinit(alloc);
                            let ch: usize = 0;
                            while (ch < num_chunks) {
                                defer ch += 1;
                                const src_r = ch * _.index + r_in;
                                let c: usize = 0;
                                while (c < n_cols) {
                                    defer c += 1;
                                    const txt = if (src_r < n_rows) records.getText(Position.init(src_r, c)) else "";
                                    try row_cells.append(alloc, txt);
                                }
                            }
                            try out.pushRow(alloc, row_cells.items);
                        }
                    },
                    .Zip => {
                        let r_in: usize = 0;
                        while (r_in < _.index) {
                            defer r_in += 1;
                            let row_cells: std.ArrayList([]const u8) = .empty;
                            defer row_cells.deinit(alloc);
                            let c: usize = 0;
                            while (c < n_cols) {
                                defer c += 1;
                                let ch: usize = 0;
                                while (ch < num_chunks) {
                                    defer ch += 1;
                                    const src_r = ch * _.index + r_in;
                                    const txt = if (src_r < n_rows) records.getText(Position.init(src_r, c)) else "";
                                    try row_cells.append(alloc, txt);
                                }
                            }
                            try out.pushRow(alloc, row_cells.items);
                        }
                    },
                    .Retain => {
                        try records.extractRange(alloc, 0, _.index, 0, n_cols);
                        dims.clear();
                        return;
                    },
                }

                records.deinit(alloc);
                records.* = out;
                dims.clear();
            },
        }
    }
}

/// Highlights the outer perimeter of a selected `Object` region with a custom border and/or border color.
/// Mirrors `tabled::settings::Highlight`.
pub struct Highlight {
    pub target: Object,
    pub border: BorderChar? = null,
    pub border_color: BorderColor? = null,

    pub static fn new(target: Object): Highlight {
        return Highlight {
            .target = target,
        };
    }

    pub static fn outline(target: Object, c: u21): Highlight {
        return Highlight {
            .target = target,
            .border = BorderChar.filled(c),
        };
    }

    pub static fn color(target: Object, bc: BorderColor): Highlight {
        return Highlight {
            .target = target,
            .border_color = bc,
        };
    }

    pub fn withBorder(b: BorderChar): Highlight {
        let copy = copyStruct(Highlight, _);
        copy.border = b;
        return copy;
    }

    pub fn withBorderColor(bc: BorderColor): Highlight {
        let copy = copyStruct(Highlight, _);
        copy.border_color = bc;
        return copy;
    }

    /// Computes the perimeter edges of all selected cells and applies border/color overrides
    /// only along the outer boundary of the selected region.
    pub fn apply(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *SpannedConfig): !void {
        let positions = try _.target.collectPositions(alloc, records);
        defer positions.deinit(alloc);
        if (positions.items.len == 0) return;

        let set: std.AutoHashMapUnmanaged(Position, void) = .{};
        defer set.deinit(alloc);
        for (p of positions.items) {
            try set.put(alloc, p, std.mem.zeroes(void));
        }

        const shape = GridShape.init(records.countRows(), records.countColumns());

        for (p of positions.items) {
            const has_top_neighbor = p.row > 0 && set.get(Position.init(p.row - 1, p.col)) != null;
            const has_bottom_neighbor = set.get(Position.init(p.row + 1, p.col)) != null;
            const has_left_neighbor = p.col > 0 && set.get(Position.init(p.row, p.col - 1)) != null;
            const has_right_neighbor = set.get(Position.init(p.row, p.col + 1)) != null;

            if (hb := _.border) {
                let b = cfg.getBorder(p, shape);
                if (!has_top_neighbor) b.top = hb.top;
                if (!has_bottom_neighbor) b.bottom = hb.bottom;
                if (!has_left_neighbor) b.left = hb.left;
                if (!has_right_neighbor) b.right = hb.right;
                if (!has_top_neighbor && !has_left_neighbor) b.left_top_corner = hb.left_top_corner;
                if (!has_top_neighbor && !has_right_neighbor) b.right_top_corner = hb.right_top_corner;
                if (!has_bottom_neighbor && !has_left_neighbor) b.left_bottom_corner = hb.left_bottom_corner;
                if (!has_bottom_neighbor && !has_right_neighbor) b.right_bottom_corner = hb.right_bottom_corner;
                try cfg.setBorder(alloc, p, b);
            }

            if (hbc := _.border_color) {
                let bc = cfg.getBorderColor(p, shape);
                if (!has_top_neighbor) bc.top = hbc.inner.top;
                if (!has_bottom_neighbor) bc.bottom = hbc.inner.bottom;
                if (!has_left_neighbor) bc.left = hbc.inner.left;
                if (!has_right_neighbor) bc.right = hbc.inner.right;
                if (!has_top_neighbor && !has_left_neighbor) bc.left_top_corner = hbc.inner.left_top_corner;
                if (!has_top_neighbor && !has_right_neighbor) bc.right_top_corner = hbc.inner.right_top_corner;
                if (!has_bottom_neighbor && !has_left_neighbor) bc.left_bottom_corner = hbc.inner.left_bottom_corner;
                if (!has_bottom_neighbor && !has_right_neighbor) bc.right_bottom_corner = hbc.inner.right_bottom_corner;
                try cfg.setBorderColor(alloc, p, bc);
            }
        }
    }
}

/// Side placement for `Shadow`.
pub enum ShadowSide {
    Top,
    Bottom,
    Left,
    Right,
}

/// Renders a drop-shadow around the table using margins and margin offsets.
/// Mirrors `tabled::settings::Shadow`.
pub struct Shadow {
    pub size: usize = 1,
    pub fill: u21 = '░',
    pub color: Color? = null,
    pub side_v: ShadowSide = .Bottom,
    pub side_h: ShadowSide = .Right,
    pub offset_v: usize = 1,
    pub offset_h: usize = 1,

    pub static fn new(size: usize): Shadow {
        return Shadow { .size = size };
    }

    pub fn setSize(size: usize): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.size = size;
        return copy;
    }

    pub fn setFill(c: u21): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.fill = c;
        return copy;
    }

    pub fn setColor(clr: Color): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.color = clr;
        return copy;
    }

    pub fn setOffset(offset: usize): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.offset_h = offset;
        return copy;
    }

    pub fn setOffsetVertical(offset: usize): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.offset_v = offset;
        return copy;
    }

    pub fn setDirection(vertical: ShadowSide, horizontal: ShadowSide): Shadow {
        let copy = copyStruct(Shadow, _);
        copy.side_v = vertical;
        copy.side_h = horizontal;
        return copy;
    }

    pub fn apply(cfg: *SpannedConfig) {
        let sides = SidesIndent.zero();
        let offsets = SidesOffset.default();

        if (_.side_v == .Bottom) {
            sides.bottom = Indent.init(_.size, _.fill);
            offsets.bottom = Offset.start(_.offset_h);
        } else {
            sides.top = Indent.init(_.size, _.fill);
            offsets.top = Offset.start(_.offset_h);
        }

        if (_.side_h == .Right) {
            sides.right = Indent.init(_.size, _.fill);
            offsets.right = Offset.start(_.offset_v);
        } else {
            sides.left = Indent.init(_.size, _.fill);
            offsets.left = Offset.start(_.offset_v);
        }

        cfg.setMargin(sides);
        cfg.setMarginOffset(offsets);

        if (clr := _.color) {
            let mclr = SidesOptAnsiBuf.empty();
            if (_.side_v == .Bottom) {
                mclr.bottom = clr.toAnsiBuf();
            } else {
                mclr.top = clr.toAnsiBuf();
            }
            if (_.side_h == .Right) {
                mclr.right = clr.toAnsiBuf();
            } else {
                mclr.left = clr.toAnsiBuf();
            }
            cfg.setMarginColor(mclr);
        }
    }
}

/// Inserts a spanning panel row or column (`Header`, `Footer`, `HorizontalPanel`, `VerticalPanel`).
/// Mirrors `tabled::settings::Panel` (`Panel::header`, `Panel::footer`, `Panel::horizontal`, `Panel::vertical`).
pub enum PanelKind {
    Header,
    Footer,
    Horizontal,
    Vertical,
}

pub struct Panel {
    pub kind: PanelKind,
    pub text: []const u8,
    pub index: usize = 0,
    pub width_override: usize? = null,
    pub alignment_h: AlignmentHorizontal? = null,
    pub alignment_v: AlignmentVertical? = null,

    pub static fn header(text: []const u8): Panel {
        return Panel {
            .kind = .Header,
            .text = text,
            .index = 0,
        };
    }

    pub static fn footer(text: []const u8): Panel {
        return Panel {
            .kind = .Footer,
            .text = text,
            .index = 0,
        };
    }

    pub static fn horizontal(row_index: usize, text: []const u8): Panel {
        return Panel {
            .kind = .Horizontal,
            .text = text,
            .index = row_index,
        };
    }

    pub static fn vertical(col_index: usize, text: []const u8): Panel {
        return Panel {
            .kind = .Vertical,
            .text = text,
            .index = col_index,
        };
    }

    pub fn width(w: usize): Panel {
        let copy = copyStruct(Panel, _);
        copy.width_override = w;
        return copy;
    }

    pub fn alignHorizontal(a: AlignmentHorizontal): Panel {
        let copy = copyStruct(Panel, _);
        copy.alignment_h = a;
        return copy;
    }

    pub fn alignVertical(a: AlignmentVertical): Panel {
        let copy = copyStruct(Panel, _);
        copy.alignment_v = a;
        return copy;
    }

    pub fn apply(
        alloc: std.mem.Allocator,
        records: *ResizableRecords,
        cfg: *SpannedConfig,
        dims: *CompleteDimension,
    ): !void {
        switch (_.kind) {
            .Header => {
                try insertHorizontalPanel(alloc, records, cfg, 0, _.text, _.alignment_h);
            },
            .Footer => {
                const row_idx = records.countRows();
                try insertHorizontalPanel(alloc, records, cfg, row_idx, _.text, _.alignment_h);
            },
            .Horizontal => {
                const row_idx = if (_.index > records.countRows()) records.countRows() else _.index;
                try insertHorizontalPanel(alloc, records, cfg, row_idx, _.text, _.alignment_h);
            },
            .Vertical => {
                const col_idx = if (_.index > records.countColumns()) records.countColumns() else _.index;
                try insertVerticalPanel(alloc, records, cfg, col_idx, _.text, _.alignment_v);
            },
        }
        dims.clear();
    }
}

fn insertHorizontalPanel(
    alloc: std.mem.Allocator,
    records: *ResizableRecords,
    cfg: *SpannedConfig,
    row_idx: usize,
    text: []const u8,
    align_h: AlignmentHorizontal?,
): !void {
    const n_cols = records.countColumns();
    if (n_cols == 0) {
        const one: [1][]const u8 = [text];
        try records.insertRow(alloc, row_idx, &one);
        return;
    }

    let row_cells: std.ArrayList([]const u8) = .empty;
    defer row_cells.deinit(alloc);
    try row_cells.append(alloc, text);
    let c: usize = 1;
    while (c < n_cols) {
        defer c += 1;
        try row_cells.append(alloc, "");
    }

    // Shift existing row/column spans at or below `row_idx` down by 1
    try shiftSpansDown(alloc, cfg, row_idx);

    try records.insertRow(alloc, row_idx, row_cells.items);
    if (n_cols > 1) {
        try cfg.setColumnSpan(alloc, Position.init(row_idx, 0), n_cols);
    }
    if (ah := align_h) {
        try cfg.setAlignmentHorizontal(alloc, Entity.cell(row_idx, 0), ah);
    }
}

fn insertVerticalPanel(
    alloc: std.mem.Allocator,
    records: *ResizableRecords,
    cfg: *SpannedConfig,
    col_idx: usize,
    text: []const u8,
    align_v: AlignmentVertical?,
): !void {
    const n_rows = records.countRows();
    if (n_rows == 0) {
        const one: [1][]const u8 = [text];
        try records.insertColumn(alloc, col_idx, &one);
        return;
    }

    let col_cells: std.ArrayList([]const u8) = .empty;
    defer col_cells.deinit(alloc);
    try col_cells.append(alloc, text);
    let r: usize = 1;
    while (r < n_rows) {
        defer r += 1;
        try col_cells.append(alloc, "");
    }

    try shiftSpansRight(alloc, cfg, col_idx);

    try records.insertColumn(alloc, col_idx, col_cells.items);
    if (n_rows > 1) {
        try cfg.setRowSpan(alloc, Position.init(0, col_idx), n_rows);
    }
    if (av := align_v) {
        try cfg.setAlignmentVertical(alloc, Entity.cell(0, col_idx), av);
    }
}

fn shiftSpansDown(alloc: std.mem.Allocator, cfg: *SpannedConfig, from_row: usize): !void {
    let col_entries: std.ArrayList(struct { pos: Position, span: usize }) = .empty;
    defer col_entries.deinit(alloc);
    let cit = cfg.span_columns.iterator();
    while (e := cit.next()) {
        let p = e.key_ptr.*;
        if (p.row >= from_row) p.row += 1;
        try col_entries.append(alloc, .{ .pos = p, .span = e.value_ptr.* });
    }
    cfg.removeColumnSpans();
    for (entry of col_entries.items) {
        try cfg.setColumnSpan(alloc, entry.pos, entry.span);
    }

    let row_entries: std.ArrayList(struct { pos: Position, span: usize }) = .empty;
    defer row_entries.deinit(alloc);
    let rit = cfg.span_rows.iterator();
    while (e := rit.next()) {
        let p = e.key_ptr.*;
        if (p.row >= from_row) p.row += 1;
        try row_entries.append(alloc, .{ .pos = p, .span = e.value_ptr.* });
    }
    cfg.removeRowSpans();
    for (entry of row_entries.items) {
        try cfg.setRowSpan(alloc, entry.pos, entry.span);
    }
}

fn shiftSpansRight(alloc: std.mem.Allocator, cfg: *SpannedConfig, from_col: usize): !void {
    let col_entries: std.ArrayList(struct { pos: Position, span: usize }) = .empty;
    defer col_entries.deinit(alloc);
    let cit = cfg.span_columns.iterator();
    while (e := cit.next()) {
        let p = e.key_ptr.*;
        if (p.col >= from_col) p.col += 1;
        try col_entries.append(alloc, .{ .pos = p, .span = e.value_ptr.* });
    }
    cfg.removeColumnSpans();
    for (entry of col_entries.items) {
        try cfg.setColumnSpan(alloc, entry.pos, entry.span);
    }

    let row_entries: std.ArrayList(struct { pos: Position, span: usize }) = .empty;
    defer row_entries.deinit(alloc);
    let rit = cfg.span_rows.iterator();
    while (e := rit.next()) {
        let p = e.key_ptr.*;
        if (p.col >= from_col) p.col += 1;
        try row_entries.append(alloc, .{ .pos = p, .span = e.value_ptr.* });
    }
    cfg.removeRowSpans();
    for (entry of row_entries.items) {
        try cfg.setRowSpan(alloc, entry.pos, entry.span);
    }
}
