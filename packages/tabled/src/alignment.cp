// Alignment, Padding, PaddingColor, PaddingExpand, Margin, and MarginColor settings.
// Ported from `tabled/src/settings/{alignment, padding, padding_color, padding_expand, margin, margin_color}/mod.rs`.

const std = @import("std");
import { copyStruct } from "./util.cp";
import {
    ANSIBuf,
    ANSIStr,
    AlignmentHorizontal,
    AlignmentVertical,
    Entity,
    Indent,
    Offset,
    Position,
    SidesAnsiStr,
    SidesIndent,
    SidesOffset,
    SidesOptAnsiBuf,
    SpannedConfig,
} from "../../papergrid/src/index.cp";

/// Horizontal or vertical cell alignment setting.
/// Mirrors `tabled::settings::Alignment`.
pub enum AlignmentTag {
    Horizontal,
    Vertical,
}

pub const Alignment = union(AlignmentTag) {
    Horizontal: AlignmentHorizontal,
    Vertical: AlignmentVertical,

    pub static fn left(): Alignment {
        return Alignment { .Horizontal = .Left };
    }

    pub static fn right(): Alignment {
        return Alignment { .Horizontal = .Right };
    }

    pub static fn center(): Alignment {
        return Alignment { .Horizontal = .Center };
    }

    pub static fn top(): Alignment {
        return Alignment { .Vertical = .Top };
    }

    pub static fn bottom(): Alignment {
        return Alignment { .Vertical = .Bottom };
    }

    pub static fn centerVertical(): Alignment {
        return Alignment { .Vertical = .Center };
    }

    pub static fn horizontal(h: AlignmentHorizontal): Alignment {
        return Alignment { .Horizontal = h };
    }

    pub static fn vertical(v: AlignmentVertical): Alignment {
        return Alignment { .Vertical = v };
    }

    /// Applies this alignment to `entity` in `SpannedConfig`.
    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        switch (_) {
            .Horizontal => |h| try cfg.setAlignmentHorizontal(alloc, entity, h),
            .Vertical => |v| try cfg.setAlignmentVertical(alloc, entity, v),
        }
    }

    /// Applies this alignment globally.
    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try _.applyEntity(alloc, cfg, Entity.global());
    }
};

/// Cell padding configuration (left, right, top, bottom indent sizes and fill characters).
/// Mirrors `tabled::settings::Padding`.
pub struct Padding {
    pub sides: SidesIndent = SidesIndent.init(Indent.spaced(1), Indent.spaced(1), Indent.zero(), Indent.zero()),

    pub static fn new(l: usize, r: usize, t: usize, b: usize): Padding {
        return Padding {
            .sides = SidesIndent.init(
                Indent.spaced(l),
                Indent.spaced(r),
                Indent.spaced(t),
                Indent.spaced(b),
            ),
        };
    }

    pub static fn zero(): Padding {
        return Padding {
            .sides = SidesIndent.zero(),
        };
    }

    pub static fn default(): Padding {
        return Padding.new(1, 1, 0, 0);
    }

    pub static fn filled(size: usize, ch: u21): Padding {
        return Padding {
            .sides = SidesIndent.filled(Indent.init(size, ch)),
        };
    }

    pub fn fill(l: u21, r: u21, t: u21, b: u21): Padding {
        let copy = copyStruct(Padding, _);
        copy.sides.left.fill = l;
        copy.sides.right.fill = r;
        copy.sides.top.fill = t;
        copy.sides.bottom.fill = b;
        return copy;
    }

    pub fn left(size: usize): Padding {
        let copy = copyStruct(Padding, _);
        copy.sides.left.size = size;
        return copy;
    }

    pub fn right(size: usize): Padding {
        let copy = copyStruct(Padding, _);
        copy.sides.right.size = size;
        return copy;
    }

    pub fn top(size: usize): Padding {
        let copy = copyStruct(Padding, _);
        copy.sides.top.size = size;
        return copy;
    }

    pub fn bottom(size: usize): Padding {
        let copy = copyStruct(Padding, _);
        copy.sides.bottom.size = size;
        return copy;
    }

    pub fn intoSides(): SidesIndent {
        return _.sides;
    }

    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        try cfg.setPadding(alloc, entity, _.sides);
    }

    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try cfg.setPadding(alloc, Entity.global(), _.sides);
    }
}

/// ANSI color overrides for cell padding sides.
/// Mirrors `tabled::settings::PaddingColor`.
pub struct PaddingColor {
    pub sides: SidesOptAnsiBuf = SidesOptAnsiBuf.empty(),

    pub static fn empty(): PaddingColor {
        return PaddingColor {};
    }

    pub static fn new(l: ANSIBuf?, r: ANSIBuf?, t: ANSIBuf?, b: ANSIBuf?): PaddingColor {
        return PaddingColor {
            .sides = SidesOptAnsiBuf.init(l, r, t, b),
        };
    }

    pub static fn filled(color: ANSIBuf): PaddingColor {
        return PaddingColor {
            .sides = SidesOptAnsiBuf.init(color, color, color, color),
        };
    }

    pub fn left(color: ANSIBuf): PaddingColor {
        let copy = copyStruct(PaddingColor, _);
        copy.sides.left = color;
        return copy;
    }

    pub fn right(color: ANSIBuf): PaddingColor {
        let copy = copyStruct(PaddingColor, _);
        copy.sides.right = color;
        return copy;
    }

    pub fn top(color: ANSIBuf): PaddingColor {
        let copy = copyStruct(PaddingColor, _);
        copy.sides.top = color;
        return copy;
    }

    pub fn bottom(color: ANSIBuf): PaddingColor {
        let copy = copyStruct(PaddingColor, _);
        copy.sides.bottom = color;
        return copy;
    }

    pub fn intoSides(): SidesOptAnsiBuf {
        return _.sides;
    }

    pub fn toSidesAnsiStr(): SidesAnsiStr {
        return SidesAnsiStr.init(
            if (l := _.sides.left) l.asRef() else ANSIStr.empty(),
            if (r := _.sides.right) r.asRef() else ANSIStr.empty(),
            if (t := _.sides.top) t.asRef() else ANSIStr.empty(),
            if (b := _.sides.bottom) b.asRef() else ANSIStr.empty(),
        );
    }

    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        try cfg.setPaddingColor(alloc, entity, _.sides);
    }

    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try cfg.setPaddingColor(alloc, Entity.global(), _.sides);
    }
}

/// Padding expansion strategy across rows/columns to equalize padding.
/// Mirrors `tabled::settings::PaddingExpand`.
pub enum PaddingExpand {
    Horizontal,
    Vertical,

    pub fn apply(alloc: std.mem.Allocator, cfg: *SpannedConfig, count_rows: usize, count_cols: usize): !void {
        switch (_) {
            .Horizontal => {
                let c: usize = 0;
                while (c < count_cols) {
                    defer c += 1;
                    let max_l: usize = 0;
                    let max_r: usize = 0;
                    let r: usize = 0;
                    while (r < count_rows) {
                        defer r += 1;
                        const p = cfg.getPadding(Position.init(r, c));
                        if (p.left.size > max_l) max_l = p.left.size;
                        if (p.right.size > max_r) max_r = p.right.size;
                    }
                    r = 0;
                    while (r < count_rows) {
                        defer r += 1;
                        let p = cfg.getPadding(Position.init(r, c));
                        p.left.size = max_l;
                        p.right.size = max_r;
                        try cfg.setPadding(alloc, Entity.cell(r, c), p);
                    }
                }
            },
            .Vertical => {
                let r: usize = 0;
                while (r < count_rows) {
                    defer r += 1;
                    let max_t: usize = 0;
                    let max_b: usize = 0;
                    let c: usize = 0;
                    while (c < count_cols) {
                        defer c += 1;
                        const p = cfg.getPadding(Position.init(r, c));
                        if (p.top.size > max_t) max_t = p.top.size;
                        if (p.bottom.size > max_b) max_b = p.bottom.size;
                    }
                    c = 0;
                    while (c < count_cols) {
                        defer c += 1;
                        let p = cfg.getPadding(Position.init(r, c));
                        p.top.size = max_t;
                        p.bottom.size = max_b;
                        try cfg.setPadding(alloc, Entity.cell(r, c), p);
                    }
                }
            },
        }
    }
}

/// Outer table margin configuration (left, right, top, bottom indent sizes, fill chars, and offsets).
/// Mirrors `tabled::settings::Margin`.
pub struct Margin {
    pub sides: SidesIndent = SidesIndent.zero(),
    pub offsets: SidesOffset = SidesOffset.default(),

    pub static fn new(l: usize, r: usize, t: usize, b: usize): Margin {
        return Margin {
            .sides = SidesIndent.init(
                Indent.spaced(l),
                Indent.spaced(r),
                Indent.spaced(t),
                Indent.spaced(b),
            ),
            .offsets = SidesOffset.default(),
        };
    }

    pub static fn zero(): Margin {
        return Margin {
            .sides = SidesIndent.zero(),
            .offsets = SidesOffset.default(),
        };
    }

    pub fn fill(l: u21, r: u21, t: u21, b: u21): Margin {
        let copy = copyStruct(Margin, _);
        copy.sides.left.fill = l;
        copy.sides.right.fill = r;
        copy.sides.top.fill = t;
        copy.sides.bottom.fill = b;
        return copy;
    }

    pub fn left(size: usize): Margin {
        let copy = copyStruct(Margin, _);
        copy.sides.left.size = size;
        return copy;
    }

    pub fn right(size: usize): Margin {
        let copy = copyStruct(Margin, _);
        copy.sides.right.size = size;
        return copy;
    }

    pub fn top(size: usize): Margin {
        let copy = copyStruct(Margin, _);
        copy.sides.top.size = size;
        return copy;
    }

    pub fn bottom(size: usize): Margin {
        let copy = copyStruct(Margin, _);
        copy.sides.bottom.size = size;
        return copy;
    }

    pub fn offset(l: Offset, r: Offset, t: Offset, b: Offset): Margin {
        let copy = copyStruct(Margin, _);
        copy.offsets = SidesOffset.init(l, r, t, b);
        return copy;
    }

    pub fn intoSides(): SidesIndent {
        return _.sides;
    }

    pub fn apply(cfg: *SpannedConfig) {
        cfg.setMargin(_.sides);
        cfg.setMarginOffset(_.offsets);
    }
}

/// ANSI color overrides for outer table margins.
/// Mirrors `tabled::settings::MarginColor`.
pub struct MarginColor {
    pub sides: SidesOptAnsiBuf = SidesOptAnsiBuf.empty(),

    pub static fn empty(): MarginColor {
        return MarginColor {};
    }

    pub static fn new(l: ANSIBuf?, r: ANSIBuf?, t: ANSIBuf?, b: ANSIBuf?): MarginColor {
        return MarginColor {
            .sides = SidesOptAnsiBuf.init(l, r, t, b),
        };
    }

    pub static fn filled(color: ANSIBuf): MarginColor {
        return MarginColor {
            .sides = SidesOptAnsiBuf.init(color, color, color, color),
        };
    }

    pub fn left(color: ANSIBuf): MarginColor {
        let copy = copyStruct(MarginColor, _);
        copy.sides.left = color;
        return copy;
    }

    pub fn right(color: ANSIBuf): MarginColor {
        let copy = copyStruct(MarginColor, _);
        copy.sides.right = color;
        return copy;
    }

    pub fn top(color: ANSIBuf): MarginColor {
        let copy = copyStruct(MarginColor, _);
        copy.sides.top = color;
        return copy;
    }

    pub fn bottom(color: ANSIBuf): MarginColor {
        let copy = copyStruct(MarginColor, _);
        copy.sides.bottom = color;
        return copy;
    }

    pub fn intoSides(): SidesOptAnsiBuf {
        return _.sides;
    }

    pub fn toSidesAnsiStr(): SidesAnsiStr {
        return SidesAnsiStr.init(
            if (l := _.sides.left) l.asRef() else ANSIStr.empty(),
            if (r := _.sides.right) r.asRef() else ANSIStr.empty(),
            if (t := _.sides.top) t.asRef() else ANSIStr.empty(),
            if (b := _.sides.bottom) b.asRef() else ANSIStr.empty(),
        );
    }

    pub fn apply(cfg: *SpannedConfig) {
        cfg.setMarginColor(_.sides);
    }
}
