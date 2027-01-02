// Writable grid renderer (`Typewriter`, `StringTypewriter`, `RecordingTypewriter`, `WritableGrid`).
// Supports all three rendering paths (`basic`, `not_spanned`, `spanned`) writing through
// a `Typewriter` callback abstraction (`start`, `finish`, `reset`, `writeStr`, `writeChar`,
// `colorizeStart`, `colorizeStop`).
//
// Ported from `papergrid/src/grid/writable/{mod.rs, grid.rs}`.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { ActiveColor, ANSIBuf, ANSIStr } from "./ansi.cp";
import { ColorsView } from "./colors.cp";
import { GridShape, SpannedConfig } from "./config_spanned.cp";
import {
    AlignmentHorizontal,
    AlignmentVertical,
    Formatting,
    Indent,
    Offset,
    Position,
    SidesIndent,
} from "./config_types.cp";
import { DimensionView } from "./dimension.cp";
import { VecRecords } from "./records.cp";
import { getLineWidth, isBlankLine, trimText, writeChar } from "./util.cp";

/// Typewriter callback vtable for custom grid output sinks (terminals, canvases, buffers, etc.).
/// Mirrors `papergrid::grid::writable::Typewriter`.
pub struct TypewriterVTable {
    pub startFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator): anyerror!void,
    pub finishFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator): anyerror!void,
    pub resetFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator): anyerror!void,
    pub writeStrFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator, text: []const u8, width: usize): anyerror!void,
    pub writeCharFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator, c: u21): anyerror!void,
    pub colorizeStartFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): anyerror!void,
    pub colorizeStopFn: fn (ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): anyerror!void,
}

/// Type-erased `Typewriter` handle wrapping a concrete sink and its `TypewriterVTable`.
pub struct Typewriter {
    pub ctx: *anyopaque,
    pub vtable: *const TypewriterVTable,

    pub static fn init(ctx: *anyopaque, vtable: *const TypewriterVTable): Typewriter {
        return Typewriter {
            ctx: ctx,
            vtable: vtable,
        };
    }

    pub fn start(alloc: std.mem.Allocator): !void {
        try _.vtable.startFn(_.ctx, alloc);
    }

    pub fn finish(alloc: std.mem.Allocator): !void {
        try _.vtable.finishFn(_.ctx, alloc);
    }

    pub fn reset(alloc: std.mem.Allocator): !void {
        try _.vtable.resetFn(_.ctx, alloc);
    }

    pub fn writeStr(alloc: std.mem.Allocator, text: []const u8, width: usize): !void {
        try _.vtable.writeStrFn(_.ctx, alloc, text, width);
    }

    pub fn writeChar(alloc: std.mem.Allocator, c: u21): !void {
        try _.vtable.writeCharFn(_.ctx, alloc, c);
    }

    pub fn colorizeStart(alloc: std.mem.Allocator, color: ANSIStr): !void {
        try _.vtable.colorizeStartFn(_.ctx, alloc, color);
    }

    pub fn colorizeStop(alloc: std.mem.Allocator, color: ANSIStr): !void {
        try _.vtable.colorizeStopFn(_.ctx, alloc, color);
    }
}

/// Built-in `Typewriter` implementation backed by `OwnedBytes`.
/// Mirrors `impl Typewriter for String`.
pub struct StringTypewriter {
    pub buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(): StringTypewriter {
        return StringTypewriter {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn items(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.buf.capacity() == 0) {
            _.buf.alloc = alloc;
        }
        return try _.buf.toOwnedSlice();
    }

    pub fn typewriter(*_): Typewriter {
        return Typewriter.init(unsafe { @ptrCast(_) }, &STRING_TYPEWRITER_VTABLE);
    }
}

fn stringTwStart(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    * = ctx;
    * = alloc;
}

fn stringTwFinish(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    * = ctx;
    * = alloc;
}

fn stringTwReset(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    const self: *StringTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try self.buf.appendByte('\n');
}

fn stringTwWriteStr(ctx: *anyopaque, alloc: std.mem.Allocator, text: []const u8, width: usize): !void {
    * = width;
    const self: *StringTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try self.buf.appendSlice(text);
}

fn stringTwWriteChar(ctx: *anyopaque, alloc: std.mem.Allocator, c: u21): !void {
    const self: *StringTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try writeChar(alloc, &self.buf, c);
}

fn stringTwColorizeStart(ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): !void {
    const self: *StringTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try color.fmtAnsiPrefix(alloc, &self.buf);
}

fn stringTwColorizeStop(ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): !void {
    const self: *StringTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try color.fmtAnsiSuffix(alloc, &self.buf);
}

const STRING_TYPEWRITER_VTABLE = TypewriterVTable {
    startFn: stringTwStart,
    finishFn: stringTwFinish,
    resetFn: stringTwReset,
    writeStrFn: stringTwWriteStr,
    writeCharFn: stringTwWriteChar,
    colorizeStartFn: stringTwColorizeStart,
    colorizeStopFn: stringTwColorizeStop,
};

/// Diagnostic/testing `Typewriter` that records call counts and captured output.
pub struct RecordingTypewriter {
    pub buf: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    pub start_calls: usize = 0,
    pub finish_calls: usize = 0,
    pub reset_calls: usize = 0,
    pub write_str_calls: usize = 0,
    pub write_char_calls: usize = 0,
    pub color_start_calls: usize = 0,
    pub color_stop_calls: usize = 0,

    pub static fn init(): RecordingTypewriter {
        return RecordingTypewriter {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buf.deinit();
    }

    pub fn items(): []const u8 {
        return _.buf.items;
    }

    pub fn typewriter(*_): Typewriter {
        return Typewriter.init(unsafe { @ptrCast(_) }, &RECORDING_TYPEWRITER_VTABLE);
    }
}

fn recTwStart(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    * = alloc;
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.start_calls += 1;
}

fn recTwFinish(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    * = alloc;
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.finish_calls += 1;
}

fn recTwReset(ctx: *anyopaque, alloc: std.mem.Allocator): !void {
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.reset_calls += 1;
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try self.buf.appendByte('\n');
}

fn recTwWriteStr(ctx: *anyopaque, alloc: std.mem.Allocator, text: []const u8, width: usize): !void {
    * = width;
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.write_str_calls += 1;
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try self.buf.appendSlice(text);
}

fn recTwWriteChar(ctx: *anyopaque, alloc: std.mem.Allocator, c: u21): !void {
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.write_char_calls += 1;
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try writeChar(alloc, &self.buf, c);
}

fn recTwColorizeStart(ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): !void {
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.color_start_calls += 1;
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try color.fmtAnsiPrefix(alloc, &self.buf);
}

fn recTwColorizeStop(ctx: *anyopaque, alloc: std.mem.Allocator, color: ANSIStr): !void {
    const self: *RecordingTypewriter = unsafe { @ptrCast(@alignCast(ctx)) };
    self.color_stop_calls += 1;
    if (self.buf.capacity() == 0) self.buf.alloc = alloc;
    try color.fmtAnsiSuffix(alloc, &self.buf);
}

const RECORDING_TYPEWRITER_VTABLE = TypewriterVTable {
    startFn: recTwStart,
    finishFn: recTwFinish,
    resetFn: recTwReset,
    writeStrFn: recTwWriteStr,
    writeCharFn: recTwWriteChar,
    colorizeStartFn: recTwColorizeStart,
    colorizeStopFn: recTwColorizeStop,
};

struct HIndent {
    pub left: usize = 0,
    pub right: usize = 0,
}

struct ColoredChar {
    pub data: u21 = ' ',
    pub color: ANSIStr? = null,
}

struct TextRenderCfg {
    pub alignment: AlignmentHorizontal,
    pub color: ANSIStr?,
    pub justification: ColoredChar,
    pub formatting: Formatting,
}

struct PrintCtx {
    pub records: *const VecRecords,
    pub cfg: *const SpannedConfig,
    pub dims: DimensionView,
    pub colors: ColorsView,
}

/// Grid renderer that outputs through a `Typewriter` sink.
/// Mirrors `papergrid::grid::writable::WritableGrid`.
pub struct WritableGrid {
    pub records: *const VecRecords,
    pub config: *const SpannedConfig,
    pub dimension: DimensionView,
    pub colors: ColorsView,

    pub static fn init(
        records: *const VecRecords,
        config: *const SpannedConfig,
        dimension: DimensionView,
        colors: ColorsView,
    ): WritableGrid {
        return WritableGrid {
            records: records,
            config: config,
            dimension: dimension,
            colors: colors,
        };
    }

    pub fn withColors(colors: ColorsView): WritableGrid {
        return WritableGrid {
            records: _.records,
            config: _.config,
            dimension: _.dimension,
            colors: colors,
        };
    }

    /// Renders the table into the given `Typewriter`.
    pub fn build(alloc: std.mem.Allocator, tw: Typewriter): !void {
        if (_.records.countColumns() == 0 || _.records.countRows() == 0) {
            return;
        }
        const ctx = PrintCtx {
            records: _.records,
            cfg: _.config,
            dims: _.dimension,
            colors: _.colors,
        };
        try tw.start(alloc);
        try printWritableGrid(alloc, tw, ctx);
        try tw.finish(alloc);
    }

    /// Convenience helper that renders through `StringTypewriter` into an owned string slice.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let stw = StringTypewriter.init();
        errdefer stw.deinit(alloc);
        try _.build(alloc, stw.typewriter());
        return try stw.toOwnedSlice(alloc);
    }
}

fn printWritableGrid(alloc: std.mem.Allocator, tw: Typewriter, ctx: PrintCtx): !void {
    const is_spanned = ctx.cfg.hasColumnSpans() || ctx.cfg.hasRowSpans();
    if (is_spanned) {
        try buildWritableSpanned(alloc, tw, ctx);
        return;
    }

    const is_basic = ctx.colors.isEmpty() &&
        !ctx.cfg.hasMargin() &&
        !ctx.cfg.hasBorderColors() &&
        !ctx.cfg.hasPaddingColor() &&
        !ctx.cfg.hasOffsetChars() &&
        !ctx.cfg.hasJustification();

    if (is_basic) {
        try buildWritableBasic(alloc, tw, ctx);
    } else {
        try buildWritableNotSpanned(alloc, tw, ctx);
    }
}

// ============================================================================
// Typewriter Color & Repeat Helpers
// ============================================================================

fn optBufToStr(opt: ANSIBuf?): ANSIStr? {
    if (b := opt) {
        if (b.isEmpty()) {
            return null;
        }
        return b.asRef();
    }
    return null;
}

fn twRepeatChar(alloc: std.mem.Allocator, tw: Typewriter, c: u21, n: usize): !void {
    let k: usize = 0;
    while (k < n) {
        defer k += 1;
        * = k;
        try tw.writeChar(alloc, c);
    }
}

fn twPrepareColoring(alloc: std.mem.Allocator, tw: Typewriter, next_color: ANSIStr?, active: *ActiveColor): !void {
    if (clr := next_color) {
        if (clr.isEmpty()) {
            if (prev := active.current) {
                try tw.colorizeStop(alloc, prev);
                active.current = null;
            }
            return;
        }
        if (prev := active.current) {
            if (!prev.eql(clr)) {
                try tw.colorizeStop(alloc, prev);
                try tw.colorizeStart(alloc, clr);
                active.current = clr;
            }
        } else {
            try tw.colorizeStart(alloc, clr);
            active.current = clr;
        }
    } else {
        if (prev := active.current) {
            try tw.colorizeStop(alloc, prev);
            active.current = null;
        }
    }
}

fn twFinishColoring(alloc: std.mem.Allocator, tw: Typewriter, active: *ActiveColor): !void {
    if (prev := active.current) {
        try tw.colorizeStop(alloc, prev);
        active.current = null;
    }
}

fn twPrintIndent(alloc: std.mem.Allocator, tw: Typewriter, c: u21, n: usize, color: ANSIStr?): !void {
    if (n == 0) {
        return;
    }
    if (clr := color) {
        try tw.colorizeStart(alloc, clr);
        try twRepeatChar(alloc, tw, c, n);
        try tw.colorizeStop(alloc, clr);
    } else {
        try twRepeatChar(alloc, tw, c, n);
    }
}

fn twPrintText(alloc: std.mem.Allocator, tw: Typewriter, text: []const u8, width: usize, color: ANSIStr?): !void {
    if (clr := color) {
        try tw.colorizeStart(alloc, clr);
        try tw.writeStr(alloc, text, width);
        try tw.colorizeStop(alloc, clr);
    } else {
        try tw.writeStr(alloc, text, width);
    }
}

fn indentFromTop(alignment: AlignmentVertical, available: usize, real: usize): usize {
    if (real >= available) {
        return 0;
    }
    return switch (alignment) {
        .Top => 0,
        .Bottom => available - real,
        .Center => (available - real) / 2,
    };
}

fn topIndent(pad: SidesIndent, alignment: AlignmentVertical, cell_height: usize, available: usize): usize {
    const height = if (available > pad.top.size) available - pad.top.size else 0;
    return indentFromTop(alignment, height, cell_height) + pad.top.size;
}

fn calculateHIndent(alignment: AlignmentHorizontal, width: usize, available: usize): HIndent {
    const diff = if (available > width) available - width else 0;
    return switch (alignment) {
        .Left => HIndent { left: 0, right: diff },
        .Right => HIndent { left: diff, right: 0 },
        .Center => blk: {
            const left = diff / 2;
            const right = diff - left;
            break :blk HIndent { left: left, right: right };
        },
    };
}

fn countEmptyLinesAtStart(records: *const VecRecords, pos: Position): usize {
    const total = records.countLines(pos);
    let count: usize = 0;
    let i: usize = 0;
    while (i < total) {
        if (isBlankLine(records.getLine(pos, i))) {
            count += 1;
            i += 1;
        } else {
            break;
        }
    }
    return count;
}

fn countEmptyLinesAtEnd(records: *const VecRecords, pos: Position): usize {
    const total = records.countLines(pos);
    let count: usize = 0;
    let i: usize = total;
    while (i > 0) {
        i -= 1;
        if (isBlankLine(records.getLine(pos, i))) {
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

fn totalWidth(cfg: *const SpannedConfig, dims: DimensionView, count_columns: usize): usize {
    let w: usize = 0;
    let i: usize = 0;
    while (i < count_columns) {
        defer i += 1;
        w += dims.getWidth(i);
    }
    return w + cfg.countVertical(count_columns);
}

fn totalHeight(cfg: *const SpannedConfig, dims: DimensionView, count_rows: usize): usize {
    let h: usize = 0;
    let i: usize = 0;
    while (i < count_rows) {
        defer i += 1;
        h += dims.getHeight(i);
    }
    return h + cfg.countHorizontal(count_rows);
}

fn twPrintIndentLines(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    indent: Indent,
    offset: Offset,
    color: ANSIStr?,
    width: usize,
): !void {
    if (indent.size == 0) {
        return;
    }
    let start_offset: usize = 0;
    let end_offset: usize = 0;
    switch (offset) {
        .Start => |s| {
            start_offset = if (s < width) s else width;
        },
        .End => |e| {
            end_offset = if (e < width) e else width;
        },
    }
    const indent_size = if (width > start_offset + end_offset) width - start_offset - end_offset else 0;

    let i: usize = 0;
    while (i < indent.size) {
        defer i += 1;
        if (start_offset > 0) {
            try twRepeatChar(alloc, tw, ' ', start_offset);
        }
        if (indent_size > 0) {
            try twPrintIndent(alloc, tw, indent.fill, indent_size, color);
        }
        if (end_offset > 0) {
            try twRepeatChar(alloc, tw, ' ', end_offset);
        }
        if (i + 1 != indent.size) {
            try tw.reset(alloc);
        }
    }
}

fn twPrintMarginTop(alloc: std.mem.Allocator, tw: Typewriter, cfg: *const SpannedConfig, width: usize): !void {
    try twPrintIndentLines(alloc, tw, cfg.getMargin().top, cfg.getMarginOffset().top, optBufToStr(cfg.getMarginColor().top), width);
}

fn twPrintMarginBottom(alloc: std.mem.Allocator, tw: Typewriter, cfg: *const SpannedConfig, width: usize): !void {
    try twPrintIndentLines(alloc, tw, cfg.getMargin().bottom, cfg.getMarginOffset().bottom, optBufToStr(cfg.getMarginColor().bottom), width);
}

fn twPrintMarginVertical(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    indent: Indent,
    offset: Offset,
    color: ANSIStr?,
    line: usize,
    height: usize,
): !void {
    if (indent.size == 0) {
        return;
    }
    switch (offset) {
        .Start => |off| {
            const clamped = if (off < height) off else height;
            if (line >= clamped) {
                try twPrintIndent(alloc, tw, indent.fill, indent.size, color);
            } else {
                try twRepeatChar(alloc, tw, ' ', indent.size);
            }
        },
        .End => |off| {
            const clamped = if (off < height) off else height;
            const pos = height - clamped;
            if (line >= pos) {
                try twRepeatChar(alloc, tw, ' ', indent.size);
            } else {
                try twPrintIndent(alloc, tw, indent.fill, indent.size, color);
            }
        },
    }
}

fn twPrintMarginLeft(alloc: std.mem.Allocator, tw: Typewriter, cfg: *const SpannedConfig, line: usize, height: usize): !void {
    try twPrintMarginVertical(alloc, tw, cfg.getMargin().left, cfg.getMarginOffset().left, optBufToStr(cfg.getMarginColor().left), line, height);
}

fn twPrintMarginRight(alloc: std.mem.Allocator, tw: Typewriter, cfg: *const SpannedConfig, line: usize, height: usize): !void {
    try twPrintMarginVertical(alloc, tw, cfg.getMargin().right, cfg.getMarginOffset().right, optBufToStr(cfg.getMarginColor().right), line, height);
}

// ============================================================================
// Path 1: writableBasic
// ============================================================================

fn buildWritableBasic(alloc: std.mem.Allocator, tw: Typewriter, ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try tw.reset(alloc);
            }
            try twPrintBasicSplitLine(alloc, tw, ctx.cfg, ctx.dims, row, shape);
            if (count_lines > 0) {
                try tw.reset(alloc);
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try tw.reset(alloc);
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try twPrintBasicGridLine(alloc, tw, ctx, row, i, shape);
            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try tw.reset(alloc);
            }
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try tw.reset(alloc);
        try twPrintBasicSplitLine(alloc, tw, ctx.cfg, ctx.dims, shape.count_rows, shape);
    }
}

fn twPrintBasicGridLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    ctx: PrintCtx,
    row: usize,
    line: usize,
    shape: GridShape,
): !void {
    const height = ctx.dims.getHeight(row);
    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const pos = Position.init(row, col);
        if (v := ctx.cfg.getVertical(pos, shape.count_cols)) {
            try tw.writeChar(alloc, v);
        }

        const width = ctx.dims.getWidth(col);
        try twPrintBasicCellLine(alloc, tw, ctx, width, height, pos, line);

        if (col + 1 == shape.count_cols) {
            if (v := ctx.cfg.getVertical(Position.init(row, col + 1), shape.count_cols)) {
                try tw.writeChar(alloc, v);
            }
        }
    }
}

fn twPrintBasicSplitLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    try twPrintBasicIntersection(alloc, tw, cfg, Position.init(row, 0), shape);
    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const width = dims.getWidth(col);
        if (width > 0) {
            const main_c = cfg.getHorizontal(Position.init(row, col), shape.count_rows) orelse ' ';
            try twRepeatChar(alloc, tw, main_c, width);
        }
        try twPrintBasicIntersection(alloc, tw, cfg, Position.init(row, col + 1), shape);
    }
}

fn twPrintBasicIntersection(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    pos: Position,
    shape: GridShape,
): !void {
    const ic = cfg.getIntersection(pos, shape) orelse return;
    if (!cfg.hasVertical(pos.col, shape.count_cols)) {
        return;
    }
    try tw.writeChar(alloc, ic);
}

fn twPrintBasicCellLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    ctx: PrintCtx,
    width: usize,
    height: usize,
    pos: Position,
    line: usize,
): !void {
    let cell_height = ctx.records.countLines(pos);
    const formatting = ctx.cfg.getFormatting(pos);
    if (formatting.vertical_trim) {
        const trimmed = countEmptyLinesAtStart(ctx.records, pos) + countEmptyLinesAtEnd(ctx.records, pos);
        cell_height = if (cell_height > trimmed) cell_height - trimmed else 0;
    }
    if (cell_height > height) {
        cell_height = height;
    }

    const pad = ctx.cfg.getPadding(pos);
    const indent = topIndent(pad, ctx.cfg.getAlignmentVertical(pos), cell_height, height);
    if (indent > line) {
        try twRepeatChar(alloc, tw, pad.top.fill, width);
        return;
    }

    let index = line - indent;
    if (cell_height <= index) {
        try twRepeatChar(alloc, tw, pad.bottom.fill, width);
        return;
    }

    if (formatting.vertical_trim) {
        index += countEmptyLinesAtStart(ctx.records, pos);
        if (index >= ctx.records.countLines(pos)) {
            try twRepeatChar(alloc, tw, pad.top.fill, width);
            return;
        }
    }

    try twRepeatChar(alloc, tw, pad.left.fill, pad.left.size);

    const avail_w = if (width > pad.left.size + pad.right.size) width - pad.left.size - pad.right.size else 0;
    const raw_line = ctx.records.getLine(pos, index);
    const line_text = if (formatting.horizontal_trim) trimText(raw_line) else raw_line;
    const line_width = if (formatting.horizontal_trim) getLineWidth(line_text) else ctx.records.getLineWidth(pos, index);
    const align_h = ctx.cfg.getAlignmentHorizontal(pos);

    if (formatting.allow_lines_alignment) {
        const ind = calculateHIndent(align_h, line_width, avail_w);
        try twRepeatChar(alloc, tw, ' ', ind.left);
        try tw.writeStr(alloc, line_text, line_width);
        try twRepeatChar(alloc, tw, ' ', ind.right);
    } else {
        let cell_width: usize = 0;
        if (formatting.horizontal_trim) {
            const n = ctx.records.countLines(pos);
            let i: usize = 0;
            while (i < n) {
                defer i += 1;
                const w = getLineWidth(trimText(ctx.records.getLine(pos, i)));
                if (w > cell_width) {
                    cell_width = w;
                }
            }
        } else {
            cell_width = ctx.records.getWidth(pos);
        }
        const ind = calculateHIndent(align_h, cell_width, avail_w);
        try twRepeatChar(alloc, tw, ' ', ind.left);
        try tw.writeStr(alloc, line_text, line_width);
        try twRepeatChar(alloc, tw, ' ', ind.right);
        const rest_w = if (cell_width > line_width) cell_width - line_width else 0;
        try twRepeatChar(alloc, tw, ' ', rest_w);
    }

    try twRepeatChar(alloc, tw, pad.right.fill, pad.right.size);
}

// ============================================================================
// Path 2: writableNotSpanned
// ============================================================================

fn buildWritableNotSpanned(alloc: std.mem.Allocator, tw: Typewriter, ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    const w_total = totalWidth(ctx.cfg, ctx.dims, shape.count_cols);
    const margin = ctx.cfg.getMargin();
    const w_with_margin = w_total + margin.left.size + margin.right.size;
    const h_total = totalHeight(ctx.cfg, ctx.dims, shape.count_rows);

    if (margin.top.size > 0) {
        try twPrintMarginTop(alloc, tw, ctx.cfg, w_with_margin);
        try tw.reset(alloc);
    }

    let table_line: usize = 0;
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try tw.reset(alloc);
            }
            try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);
            try twPrintStyledSplitLine(alloc, tw, ctx.cfg, ctx.dims, row, shape);
            try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);

            if (count_lines > 0) {
                try tw.reset(alloc);
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
            table_line += 1;
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try tw.reset(alloc);
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);

            let col: usize = 0;
            while (col < shape.count_cols) {
                defer col += 1;
                const pos = Position.init(row, col);
                try twPrintStyledVerticalChar(alloc, tw, ctx.cfg, pos, i, count_lines, shape.count_cols);

                const width = ctx.dims.getWidth(col);
                try twPrintStyledCellLine(alloc, tw, ctx, width, count_lines, pos, i);

                if (col + 1 == shape.count_cols) {
                    try twPrintStyledVerticalChar(alloc, tw, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                }
            }

            try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);

            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try tw.reset(alloc);
            }
            table_line += 1;
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try tw.reset(alloc);
        try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);
        try twPrintStyledSplitLine(alloc, tw, ctx.cfg, ctx.dims, shape.count_rows, shape);
        try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);
    }

    if (margin.bottom.size > 0) {
        try tw.reset(alloc);
        try twPrintMarginBottom(alloc, tw, ctx.cfg, w_with_margin);
    }
}

fn twPrintStyledSplitLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    dims: DimensionView,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try twPrintStyledIntersection(alloc, tw, cfg, Position.init(row, 0), shape, &active);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const width = dims.getWidth(col);
        if (width > 0) {
            const pos = Position.init(row, col);
            if (main_c := cfg.getHorizontal(pos, shape.count_rows)) {
                const clr = optBufToStr(cfg.getHorizontalColor(pos, shape.count_rows));
                try twPrepareColoring(alloc, tw, clr, &active);
                try twPrintHorizontalBorder(alloc, tw, cfg, pos, width, main_c, active.current);
            } else {
                try twRepeatChar(alloc, tw, ' ', width);
            }
        }
        try twPrintStyledIntersection(alloc, tw, cfg, Position.init(row, col + 1), shape, &active);
    }

    try twFinishColoring(alloc, tw, &active);
}

fn twPrintStyledIntersection(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    pos: Position,
    shape: GridShape,
    active: *ActiveColor,
): !void {
    const ic = cfg.getIntersection(pos, shape) orelse return;
    if (!cfg.hasVertical(pos.col, shape.count_cols)) {
        return;
    }
    const clr = optBufToStr(cfg.getIntersectionColor(pos, shape));
    try twPrepareColoring(alloc, tw, clr, active);
    try tw.writeChar(alloc, ic);
}

fn twPrintStyledVerticalChar(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    pos: Position,
    line: usize,
    count_lines: usize,
    count_columns: usize,
): !void {
    const base_symbol = cfg.getVertical(pos, count_columns) orelse return;
    const symbol = cfg.lookupVerticalChar(pos, line, count_lines) orelse base_symbol;
    const base_clr = optBufToStr(cfg.getVerticalColor(pos, count_columns));
    const color = base_clr orelse optBufToStr(cfg.lookupVerticalColor(pos, line, count_lines));

    if (clr := color) {
        try tw.colorizeStart(alloc, clr);
        try tw.writeChar(alloc, symbol);
        try tw.colorizeStop(alloc, clr);
    } else {
        try tw.writeChar(alloc, symbol);
    }
}

fn twPrintHorizontalBorder(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    cfg: *const SpannedConfig,
    pos: Position,
    width: usize,
    c: u21,
    used_color: ANSIStr?,
): !void {
    if (!cfg.isOverriddenHorizontal(pos)) {
        try twRepeatChar(alloc, tw, c, width);
        return;
    }

    let i: usize = 0;
    while (i < width) {
        defer i += 1;
        const ch = cfg.lookupHorizontalChar(pos, i, width) orelse c;
        const ov_clr = optBufToStr(cfg.lookupHorizontalColor(pos, i, width));
        if (clr := ov_clr) {
            if (prev := used_color) {
                try tw.colorizeStop(alloc, prev);
                try tw.colorizeStart(alloc, clr);
                try tw.writeChar(alloc, ch);
                try tw.colorizeStop(alloc, clr);
                try tw.colorizeStart(alloc, prev);
            } else {
                try tw.colorizeStart(alloc, clr);
                try tw.writeChar(alloc, ch);
                try tw.colorizeStop(alloc, clr);
            }
        } else {
            try tw.writeChar(alloc, ch);
        }
    }
}

fn twPrintStyledCellLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    ctx: PrintCtx,
    width: usize,
    height: usize,
    pos: Position,
    line: usize,
): !void {
    let cell_height = ctx.records.countLines(pos);
    const formatting = ctx.cfg.getFormatting(pos);
    if (formatting.vertical_trim) {
        const trimmed = countEmptyLinesAtStart(ctx.records, pos) + countEmptyLinesAtEnd(ctx.records, pos);
        cell_height = if (cell_height > trimmed) cell_height - trimmed else 0;
    }
    if (cell_height > height) {
        cell_height = height;
    }

    const pad = ctx.cfg.getPadding(pos);
    const pad_color = ctx.cfg.getPaddingColor(pos);
    const indent = topIndent(pad, ctx.cfg.getAlignmentVertical(pos), cell_height, height);
    if (indent > line) {
        try twPrintIndent(alloc, tw, pad.top.fill, width, optBufToStr(pad_color.top));
        return;
    }

    let index = line - indent;
    if (cell_height <= index) {
        try twPrintIndent(alloc, tw, pad.bottom.fill, width, optBufToStr(pad_color.bottom));
        return;
    }

    if (formatting.vertical_trim) {
        index += countEmptyLinesAtStart(ctx.records, pos);
        if (index >= ctx.records.countLines(pos)) {
            try twPrintIndent(alloc, tw, pad.top.fill, width, optBufToStr(pad_color.top));
            return;
        }
    }

    try twPrintIndent(alloc, tw, pad.left.fill, pad.left.size, optBufToStr(pad_color.left));

    const avail_w = if (width > pad.left.size + pad.right.size) width - pad.left.size - pad.right.size else 0;
    const line_cfg = TextRenderCfg {
        alignment: ctx.cfg.getAlignmentHorizontal(pos),
        color: ctx.colors.getColor(pos),
        justification: ColoredChar {
            data: ctx.cfg.getJustification(pos),
            color: optBufToStr(ctx.cfg.getJustificationColor(pos)),
        },
        formatting: formatting,
    };

    try twPrintStyledLine(alloc, tw, ctx.records, pos, index, avail_w, line_cfg);
    try twPrintIndent(alloc, tw, pad.right.fill, pad.right.size, optBufToStr(pad_color.right));
}

fn twPrintStyledLine(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    records: *const VecRecords,
    pos: Position,
    index: usize,
    available: usize,
    text_cfg: TextRenderCfg,
): !void {
    const raw_line = records.getLine(pos, index);
    const line_text = if (text_cfg.formatting.horizontal_trim) trimText(raw_line) else raw_line;
    const line_width = if (text_cfg.formatting.horizontal_trim) getLineWidth(line_text) else records.getLineWidth(pos, index);

    if (text_cfg.formatting.allow_lines_alignment) {
        const ind = calculateHIndent(text_cfg.alignment, line_width, available);
        try twPrintIndent(alloc, tw, text_cfg.justification.data, ind.left, text_cfg.justification.color);
        try twPrintText(alloc, tw, line_text, line_width, text_cfg.color);
        try twPrintIndent(alloc, tw, text_cfg.justification.data, ind.right, text_cfg.justification.color);
        return;
    }

    let cell_width: usize = 0;
    if (text_cfg.formatting.horizontal_trim) {
        const n = records.countLines(pos);
        let i: usize = 0;
        while (i < n) {
            defer i += 1;
            const w = getLineWidth(trimText(records.getLine(pos, i)));
            if (w > cell_width) {
                cell_width = w;
            }
        }
    } else {
        cell_width = records.getWidth(pos);
    }

    const ind = calculateHIndent(text_cfg.alignment, cell_width, available);
    try twPrintIndent(alloc, tw, text_cfg.justification.data, ind.left, text_cfg.justification.color);
    try twPrintText(alloc, tw, line_text, line_width, text_cfg.color);
    try twPrintIndent(alloc, tw, text_cfg.justification.data, ind.right, text_cfg.justification.color);

    const rest_w = if (cell_width > line_width) cell_width - line_width else 0;
    try twPrintIndent(alloc, tw, text_cfg.justification.data, rest_w, text_cfg.justification.color);
}

// ============================================================================
// Path 3: writableSpanned
// ============================================================================

fn rangeWidth(dims: DimensionView, start: usize, end: usize): usize {
    let w: usize = 0;
    let i: usize = start;
    while (i < end) {
        w += dims.getWidth(i);
        i += 1;
    }
    return w;
}

fn rangeHeight(dims: DimensionView, start: usize, end: usize): usize {
    let h: usize = 0;
    let i: usize = start;
    while (i < end) {
        h += dims.getHeight(i);
        i += 1;
    }
    return h;
}

fn countVerticalsRange(cfg: *const SpannedConfig, start: usize, end: usize, max_cols: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasVertical(i, max_cols)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn countHorizontalsRange(cfg: *const SpannedConfig, start: usize, end: usize, max_rows: usize): usize {
    if (end <= start + 1) {
        return 0;
    }
    let count: usize = 0;
    let i: usize = start + 1;
    while (i < end) {
        if (cfg.hasHorizontal(i, max_rows)) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

fn getCellWidth(cfg: *const SpannedConfig, dims: DimensionView, pos: Position, max_cols: usize): usize {
    if (span := cfg.getColumnSpan(pos)) {
        const end = if (pos.col + span <= max_cols) pos.col + span else max_cols;
        return rangeWidth(dims, pos.col, end) + countVerticalsRange(cfg, pos.col, end, max_cols);
    }
    return dims.getWidth(pos.col);
}

fn getCellHeight(cfg: *const SpannedConfig, dims: DimensionView, pos: Position, max_rows: usize): usize {
    if (span := cfg.getRowSpan(pos)) {
        const end = if (pos.row + span <= max_rows) pos.row + span else max_rows;
        return rangeHeight(dims, pos.row, end) + countHorizontalsRange(cfg, pos.row, end, max_rows);
    }
    return dims.getHeight(pos.row);
}

fn closestVisibleRow(cfg: *const SpannedConfig, pos: Position): usize? {
    let cur_row = pos.row;
    while (true) {
        if (cfg.isCellVisible(Position.init(cur_row, pos.col))) {
            return cur_row;
        }
        if (cur_row == 0) {
            return null;
        }
        cur_row -= 1;
    }
}

fn buildWritableSpanned(alloc: std.mem.Allocator, tw: Typewriter, ctx: PrintCtx): !void {
    const shape = GridShape.init(ctx.records.countRows(), ctx.records.countColumns());
    const w_total = totalWidth(ctx.cfg, ctx.dims, shape.count_cols);
    const margin = ctx.cfg.getMargin();
    const w_with_margin = w_total + margin.left.size + margin.right.size;
    const h_total = totalHeight(ctx.cfg, ctx.dims, shape.count_rows);

    if (margin.top.size > 0) {
        try twPrintMarginTop(alloc, tw, ctx.cfg, w_with_margin);
        try tw.reset(alloc);
    }

    let table_line: usize = 0;
    let prev_empty_horizontal = false;

    let row: usize = 0;
    while (row < shape.count_rows) {
        defer row += 1;
        const count_lines = ctx.dims.getHeight(row);

        if (ctx.cfg.hasHorizontal(row, shape.count_rows)) {
            if (prev_empty_horizontal) {
                try tw.reset(alloc);
            }
            try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);
            try twPrintSplitLineSpanned(alloc, tw, ctx, row, shape);
            try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);

            if (count_lines > 0) {
                try tw.reset(alloc);
                prev_empty_horizontal = false;
            } else {
                prev_empty_horizontal = true;
            }
            table_line += 1;
        } else if (count_lines > 0 && prev_empty_horizontal) {
            try tw.reset(alloc);
            prev_empty_horizontal = false;
        }

        let i: usize = 0;
        while (i < count_lines) {
            defer i += 1;
            try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);

            let col: usize = 0;
            while (col < shape.count_cols) {
                defer col += 1;
                const pos = Position.init(row, col);

                if (ctx.cfg.isCellCoveredByBothSpans(pos) || ctx.cfg.isCellCoveredByColumnSpan(pos)) {
                    if (col + 1 == shape.count_cols) {
                        try twPrintStyledVerticalChar(alloc, tw, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                    }
                    continue;
                }

                try twPrintStyledVerticalChar(alloc, tw, ctx.cfg, pos, i, count_lines, shape.count_cols);

                if (ctx.cfg.isCellCoveredByRowSpan(pos)) {
                    const original_row = closestVisibleRow(ctx.cfg, pos) orelse 0;
                    let skip_lines: usize = rangeHeight(ctx.dims, original_row, row);
                    let r_idx: usize = original_row + 1;
                    while (r_idx <= row) {
                        if (ctx.cfg.hasHorizontal(r_idx, shape.count_rows)) {
                            skip_lines += 1;
                        }
                        r_idx += 1;
                    }
                    const orig_pos = Position.init(original_row, col);
                    const width = getCellWidth(ctx.cfg, ctx.dims, orig_pos, shape.count_cols);
                    const height = getCellHeight(ctx.cfg, ctx.dims, orig_pos, shape.count_rows);
                    try twPrintStyledCellLine(alloc, tw, ctx, width, height, orig_pos, i + skip_lines);
                } else {
                    const width = getCellWidth(ctx.cfg, ctx.dims, pos, shape.count_cols);
                    const height = getCellHeight(ctx.cfg, ctx.dims, pos, shape.count_rows);
                    try twPrintStyledCellLine(alloc, tw, ctx, width, height, pos, i);
                }

                if (col + 1 == shape.count_cols) {
                    try twPrintStyledVerticalChar(alloc, tw, ctx.cfg, Position.init(row, col + 1), i, count_lines, shape.count_cols);
                }
            }

            try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);

            const is_last_line = i + 1 == count_lines;
            const is_last_row = row + 1 == shape.count_rows;
            if (!(is_last_line && is_last_row)) {
                try tw.reset(alloc);
            }
            table_line += 1;
        }
    }

    if (ctx.cfg.hasHorizontal(shape.count_rows, shape.count_rows)) {
        try tw.reset(alloc);
        try twPrintMarginLeft(alloc, tw, ctx.cfg, table_line, h_total);
        try twPrintStyledSplitLine(alloc, tw, ctx.cfg, ctx.dims, shape.count_rows, shape);
        try twPrintMarginRight(alloc, tw, ctx.cfg, table_line, h_total);
    }

    if (margin.bottom.size > 0) {
        try tw.reset(alloc);
        try twPrintMarginBottom(alloc, tw, ctx.cfg, w_with_margin);
    }
}

fn twPrintSplitLineSpanned(
    alloc: std.mem.Allocator,
    tw: Typewriter,
    ctx: PrintCtx,
    row: usize,
    shape: GridShape,
): !void {
    let active = ActiveColor.init();
    try twPrintStyledIntersection(alloc, tw, ctx.cfg, Position.init(row, 0), shape, &active);

    let col: usize = 0;
    while (col < shape.count_cols) {
        defer col += 1;
        const pos = Position.init(row, col);
        if (ctx.cfg.isCellCoveredByBothSpans(pos)) {
            continue;
        }

        if (ctx.cfg.isCellCoveredByRowSpan(pos)) {
            try twPrepareColoring(alloc, tw, null, &active);

            const original_row = closestVisibleRow(ctx.cfg, pos) orelse 0;
            let skip_lines: usize = rangeHeight(ctx.dims, original_row, row);
            if (row > 0) {
                let r_idx: usize = original_row;
                while (r_idx < row - 1) {
                    if (ctx.cfg.hasHorizontal(r_idx + 1, shape.count_rows)) {
                        skip_lines += 1;
                    }
                    r_idx += 1;
                }
            }

            const orig_pos = Position.init(original_row, col);
            const height = getCellHeight(ctx.cfg, ctx.dims, orig_pos, shape.count_rows);
            const width = getCellWidth(ctx.cfg, ctx.dims, orig_pos, shape.count_cols);
            try twPrintStyledCellLine(alloc, tw, ctx, width, height, orig_pos, skip_lines);

            let right_col = col;
            if (cspan := ctx.cfg.getColumnSpan(orig_pos)) {
                if (cspan > 1) {
                    right_col += cspan - 1;
                }
            }
            try twPrintStyledIntersection(alloc, tw, ctx.cfg, Position.init(row, right_col + 1), shape, &active);
            continue;
        }

        const width = ctx.dims.getWidth(col);
        if (width > 0) {
            if (main_c := ctx.cfg.getHorizontal(pos, shape.count_rows)) {
                const clr = optBufToStr(ctx.cfg.getHorizontalColor(pos, shape.count_rows));
                try twPrepareColoring(alloc, tw, clr, &active);
                try twPrintHorizontalBorder(alloc, tw, ctx.cfg, pos, width, main_c, active.current);
            } else {
                try twRepeatChar(alloc, tw, ' ', width);
            }
        }

        try twPrintStyledIntersection(alloc, tw, ctx.cfg, Position.init(row, col + 1), shape, &active);
    }

    try twFinishColoring(alloc, tw, &active);
}
