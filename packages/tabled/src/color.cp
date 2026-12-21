// ANSI Color primitives, BorderColor, and Colorization themes for `tabled`.
// Ported from `tabled/src/settings/color/mod.rs`, `tabled/src/settings/style/border_color.rs`,
// and `tabled/src/settings/themes/colorization.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { copyStruct } from "./util.cp";
import {
    ANSI_RESET,
    ANSIBuf,
    ANSIStr,
    BorderAnsiBuf,
    BorderAnsiStr,
    BordersAnsiBuf,
    BordersAnsiStr,
    Entity,
    Position,
    SpannedConfig,
    VecRecords,
} from "../../papergrid/src/index.cp";
import { ColoredConfig } from "./grid_config.cp";
import { Object } from "./object.cp";

/// Complete ANSI SGR color & text attribute representation.
/// Supports standard 16 foreground/background colors, bright variants, 256-color palette,
/// 24-bit TrueColor RGB, bold/dim/italic/underline/blink/reverse/hidden/strikethrough,
/// and combining multiple colors via `combine()`.
/// Mirrors `tabled::settings::Color`.
pub struct Color {
    pub inner: ANSIBuf = ANSIBuf.empty(),

    // ---- Foreground Standard Colors ----
    pub const FG_BLACK: Color = Color.fromStatic("\x1b[30m");
    pub const FG_RED: Color = Color.fromStatic("\x1b[31m");
    pub const FG_GREEN: Color = Color.fromStatic("\x1b[32m");
    pub const FG_YELLOW: Color = Color.fromStatic("\x1b[33m");
    pub const FG_BLUE: Color = Color.fromStatic("\x1b[34m");
    pub const FG_MAGENTA: Color = Color.fromStatic("\x1b[35m");
    pub const FG_CYAN: Color = Color.fromStatic("\x1b[36m");
    pub const FG_WHITE: Color = Color.fromStatic("\x1b[37m");

    // ---- Foreground Bright Colors ----
    pub const FG_BRIGHT_BLACK: Color = Color.fromStatic("\x1b[90m");
    pub const FG_BRIGHT_RED: Color = Color.fromStatic("\x1b[91m");
    pub const FG_BRIGHT_GREEN: Color = Color.fromStatic("\x1b[92m");
    pub const FG_BRIGHT_YELLOW: Color = Color.fromStatic("\x1b[93m");
    pub const FG_BRIGHT_BLUE: Color = Color.fromStatic("\x1b[94m");
    pub const FG_BRIGHT_MAGENTA: Color = Color.fromStatic("\x1b[95m");
    pub const FG_BRIGHT_CYAN: Color = Color.fromStatic("\x1b[96m");
    pub const FG_BRIGHT_WHITE: Color = Color.fromStatic("\x1b[97m");

    // ---- Background Standard Colors ----
    pub const BG_BLACK: Color = Color.fromStatic("\x1b[40m");
    pub const BG_RED: Color = Color.fromStatic("\x1b[41m");
    pub const BG_GREEN: Color = Color.fromStatic("\x1b[42m");
    pub const BG_YELLOW: Color = Color.fromStatic("\x1b[43m");
    pub const BG_BLUE: Color = Color.fromStatic("\x1b[44m");
    pub const BG_MAGENTA: Color = Color.fromStatic("\x1b[45m");
    pub const BG_CYAN: Color = Color.fromStatic("\x1b[46m");
    pub const BG_WHITE: Color = Color.fromStatic("\x1b[47m");

    // ---- Background Bright Colors ----
    pub const BG_BRIGHT_BLACK: Color = Color.fromStatic("\x1b[100m");
    pub const BG_BRIGHT_RED: Color = Color.fromStatic("\x1b[101m");
    pub const BG_BRIGHT_GREEN: Color = Color.fromStatic("\x1b[102m");
    pub const BG_BRIGHT_YELLOW: Color = Color.fromStatic("\x1b[103m");
    pub const BG_BRIGHT_BLUE: Color = Color.fromStatic("\x1b[104m");
    pub const BG_BRIGHT_MAGENTA: Color = Color.fromStatic("\x1b[105m");
    pub const BG_BRIGHT_CYAN: Color = Color.fromStatic("\x1b[106m");
    pub const BG_BRIGHT_WHITE: Color = Color.fromStatic("\x1b[107m");

    // ---- Text Style Attributes ----
    pub const BOLD: Color = Color.fromStatic("\x1b[1m");
    pub const DIM: Color = Color.fromStatic("\x1b[2m");
    pub const ITALIC: Color = Color.fromStatic("\x1b[3m");
    pub const UNDERLINE: Color = Color.fromStatic("\x1b[4m");
    pub const BLINK: Color = Color.fromStatic("\x1b[5m");
    pub const REVERSE: Color = Color.fromStatic("\x1b[7m");
    pub const HIDDEN: Color = Color.fromStatic("\x1b[8m");
    pub const STRIKE: Color = Color.fromStatic("\x1b[9m");

    /// Creates an empty (no-op) `Color`.
    pub static fn empty(): Color {
        return Color { .inner = ANSIBuf.empty() };
    }

    /// Creates a borrowed `Color` from a static ANSI prefix with standard `\x1b[0m` reset.
    pub static fn fromStatic(prefix: []const u8): Color {
        return Color {
            .inner = ANSIBuf.borrowed(prefix, ANSI_RESET),
        };
    }

    /// Creates a borrowed `Color` with custom prefix and suffix.
    pub static fn new(prefix: []const u8, suffix: []const u8): Color {
        return Color {
            .inner = ANSIBuf.borrowed(prefix, suffix),
        };
    }

    /// Creates an owned `Color` with heap-duplicated prefix and suffix.
    pub static fn newOwned(alloc: std.mem.Allocator, prefix: []const u8, suffix: []const u8): !Color {
        return Color {
            .inner = try ANSIBuf.init(alloc, prefix, suffix),
        };
    }

    /// Creates a 24-bit TrueColor foreground color (`\x1b[38;2;r;g;bm`).
    pub static fn rgbFg(alloc: std.mem.Allocator, r: u8, g: u8, b: u8): !Color {
        const prefix = try std.fmt.allocPrint(alloc, "\x1b[38;2;{d};{d};{d}m", .{ r, g, b });
        defer { unsafe { alloc.free(prefix); } }
        return try Color.newOwned(alloc, prefix, ANSI_RESET);
    }

    /// Creates a 24-bit TrueColor background color (`\x1b[48;2;r;g;bm`).
    pub static fn rgbBg(alloc: std.mem.Allocator, r: u8, g: u8, b: u8): !Color {
        const prefix = try std.fmt.allocPrint(alloc, "\x1b[48;2;{d};{d};{d}m", .{ r, g, b });
        defer { unsafe { alloc.free(prefix); } }
        return try Color.newOwned(alloc, prefix, ANSI_RESET);
    }

    /// Creates a 256-color palette foreground color (`\x1b[38;5;Nm`).
    pub static fn fg256(alloc: std.mem.Allocator, code: u8): !Color {
        const prefix = try std.fmt.allocPrint(alloc, "\x1b[38;5;{d}m", .{ code });
        defer { unsafe { alloc.free(prefix); } }
        return try Color.newOwned(alloc, prefix, ANSI_RESET);
    }

    /// Creates a 256-color palette background color (`\x1b[48;5;Nm`).
    pub static fn bg256(alloc: std.mem.Allocator, code: u8): !Color {
        const prefix = try std.fmt.allocPrint(alloc, "\x1b[48;5;{d}m", .{ code });
        defer { unsafe { alloc.free(prefix); } }
        return try Color.newOwned(alloc, prefix, ANSI_RESET);
    }

    /// Combines two `Color` values by concatenating their prefixes (and suffixes if non-standard).
    pub fn combine(alloc: std.mem.Allocator, other: Color): !Color {
        let pre = OwnedBytes.init(alloc);
        try pre.appendSlice(_.inner.getPrefix());
        try pre.appendSlice(other.inner.getPrefix());

        const suf = if (other.inner.getSuffix().len > 0) other.inner.getSuffix() else _.inner.getSuffix();
        return try Color.newOwned(alloc, pre.items, suf);
    }

    /// Releases any owned heap buffers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Clones this `Color` into an owned `Color`.
    pub fn clone(alloc: std.mem.Allocator): !Color {
        return Color {
            .inner = try _.inner.clone(alloc),
        };
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn getPrefix(): []const u8 {
        return _.inner.getPrefix();
    }

    pub fn getSuffix(): []const u8 {
        return _.inner.getSuffix();
    }

    pub fn toAnsiStr(): ANSIStr {
        return _.inner.asRef();
    }

    pub fn toAnsiBuf(): ANSIBuf {
        return _.inner;
    }

    /// Wraps `text` with this color's ANSI prefix and suffix.
    pub fn colorize(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.toAnsiStr().fmtWrapped(alloc, &out, text);
        return try out.toOwnedSlice(alloc);
    }

    /// Applies this color to `entity` in `ColoredConfig`.
    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *ColoredConfig, entity: Entity): !void {
        const owned = try _.inner.clone(alloc);
        try cfg.setColor(alloc, entity, owned);
    }

    /// Applies this color globally in `ColoredConfig`.
    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *ColoredConfig): !void {
        try _.applyEntity(alloc, cfg, Entity.global());
    }
}

/// Cell-level and table-level border color configuration.
/// Mirrors `tabled::settings::style::BorderColor`.
pub struct BorderColor {
    pub inner: BorderAnsiBuf = BorderAnsiBuf.empty(),

    pub static fn empty(): BorderColor {
        return BorderColor {};
    }

    pub static fn filled(color: Color): BorderColor {
        return BorderColor {
            .inner = BorderAnsiBuf.filled(color.toAnsiBuf()),
        };
    }

    pub static fn new(
        t: Color?,
        b: Color?,
        l: Color?,
        r: Color?,
        tl: Color?,
        tr: Color?,
        bl: Color?,
        br: Color?,
    ): BorderColor {
        return BorderColor {
            .inner = BorderAnsiBuf.init(
                if (c := t) c.toAnsiBuf() else null,
                if (c := b) c.toAnsiBuf() else null,
                if (c := l) c.toAnsiBuf() else null,
                if (c := r) c.toAnsiBuf() else null,
                if (c := tl) c.toAnsiBuf() else null,
                if (c := tr) c.toAnsiBuf() else null,
                if (c := bl) c.toAnsiBuf() else null,
                if (c := br) c.toAnsiBuf() else null,
            ),
        };
    }

    pub fn top(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.top = color.toAnsiBuf();
        return copy;
    }

    pub fn bottom(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.bottom = color.toAnsiBuf();
        return copy;
    }

    pub fn left(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.left = color.toAnsiBuf();
        return copy;
    }

    pub fn right(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.right = color.toAnsiBuf();
        return copy;
    }

    pub fn cornerTopLeft(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.left_top_corner = color.toAnsiBuf();
        return copy;
    }

    pub fn cornerTopRight(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.right_top_corner = color.toAnsiBuf();
        return copy;
    }

    pub fn cornerBottomLeft(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.left_bottom_corner = color.toAnsiBuf();
        return copy;
    }

    pub fn cornerBottomRight(color: Color): BorderColor {
        let copy = copyStruct(BorderColor, _);
        copy.inner.right_bottom_corner = color.toAnsiBuf();
        return copy;
    }

    pub fn intoInner(): BorderAnsiBuf {
        return _.inner;
    }

    /// Converts into a full `BordersAnsiBuf` applying the side colors globally.
    pub fn toBordersAnsiBuf(): BordersAnsiBuf {
        return BordersAnsiBuf {
            .top = _.inner.top,
            .top_left = _.inner.left_top_corner,
            .top_right = _.inner.right_top_corner,
            .top_intersection = _.inner.top,
            .bottom = _.inner.bottom,
            .bottom_left = _.inner.left_bottom_corner,
            .bottom_right = _.inner.right_bottom_corner,
            .bottom_intersection = _.inner.bottom,
            .horizontal = _.inner.top,
            .left_intersection = _.inner.left,
            .right_intersection = _.inner.right,
            .intersection = _.inner.top,
            .left = _.inner.left,
            .right = _.inner.right,
            .vertical = _.inner.left,
        };
    }

    /// Converts into `BordersAnsiStr` for `CompactTable`.
    pub fn toBordersAnsiStr(): BordersAnsiStr {
        return BordersAnsiStr {
            .top = if (c := _.inner.top) c.asRef() else null,
            .top_left = if (c := _.inner.left_top_corner) c.asRef() else null,
            .top_right = if (c := _.inner.right_top_corner) c.asRef() else null,
            .top_intersection = if (c := _.inner.top) c.asRef() else null,
            .bottom = if (c := _.inner.bottom) c.asRef() else null,
            .bottom_left = if (c := _.inner.left_bottom_corner) c.asRef() else null,
            .bottom_right = if (c := _.inner.right_bottom_corner) c.asRef() else null,
            .bottom_intersection = if (c := _.inner.bottom) c.asRef() else null,
            .horizontal = if (c := _.inner.top) c.asRef() else null,
            .left_intersection = if (c := _.inner.left) c.asRef() else null,
            .right_intersection = if (c := _.inner.right) c.asRef() else null,
            .intersection = if (c := _.inner.top) c.asRef() else null,
            .left = if (c := _.inner.left) c.asRef() else null,
            .right = if (c := _.inner.right) c.asRef() else null,
            .vertical = if (c := _.inner.left) c.asRef() else null,
        };
    }

    pub fn applyCell(alloc: std.mem.Allocator, cfg: *SpannedConfig, pos: Position): !void {
        try cfg.setBorderColor(alloc, pos, _.inner);
    }

    pub fn applyGlobal(cfg: *SpannedConfig) {
        cfg.setBordersColor(_.toBordersAnsiBuf());
    }
}

/// Pattern mode for `Colorization`.
pub enum ColorizationKind {
    Exact,
    Rows,
    Columns,
    Chess,
}

/// Applies repeating color patterns across rows, columns, checkerboard cells, or a specific `Object`.
/// Mirrors `tabled::settings::themes::Colorization`.
pub struct Colorization {
    pub kind: ColorizationKind,
    pub colors: []const Color,
    pub target: Object = Object.global(),
    pub chess_white: Color = Color.empty(),
    pub chess_black: Color = Color.empty(),

    /// Colors entities matching `target` by cycling through `colors`.
    pub static fn exact(colors: []const Color, target: Object): Colorization {
        return Colorization {
            .kind = .Exact,
            .colors = colors,
            .target = target,
        };
    }

    /// Alternates/cycles `colors` across rows.
    pub static fn rows(colors: []const Color): Colorization {
        return Colorization {
            .kind = .Rows,
            .colors = colors,
        };
    }

    /// Alternates/cycles `colors` across columns.
    pub static fn columns(colors: []const Color): Colorization {
        return Colorization {
            .kind = .Columns,
            .colors = colors,
        };
    }

    /// Applies a checkerboard pattern alternating `white` and `black`.
    pub static fn chess(white: Color, black: Color): Colorization {
        const empty_slice: std.ArrayList(Color) = .empty;
        return Colorization {
            .kind = .Chess,
            .colors = empty_slice.items,
            .chess_white = white,
            .chess_black = black,
        };
    }

    /// Applies this `Colorization` to `cfg` using `records` for dimensions.
    pub fn apply(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *ColoredConfig): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        if (n_rows == 0 || n_cols == 0) return;

        switch (_.kind) {
            .Rows => {
                if (_.colors.len == 0) return;
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    const clr = _.colors[r % _.colors.len];
                    try clr.applyEntity(alloc, cfg, Entity.row(r));
                }
            },
            .Columns => {
                if (_.colors.len == 0) return;
                let c: usize = 0;
                while (c < n_cols) {
                    defer c += 1;
                    const clr = _.colors[c % _.colors.len];
                    try clr.applyEntity(alloc, cfg, Entity.column(c));
                }
            },
            .Chess => {
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const clr = if (((r + c) % 2) == 0) _.chess_white else _.chess_black;
                        try clr.applyEntity(alloc, cfg, Entity.cell(r, c));
                    }
                }
            },
            .Exact => {
                if (_.colors.len == 0) return;
                let entities: std.ArrayList(Entity) = .empty;
                defer entities.deinit(alloc);
                try _.target.collectEntities(alloc, records, &entities);
                let i: usize = 0;
                while (i < entities.items.len) {
                    defer i += 1;
                    const clr = _.colors[i % _.colors.len];
                    try clr.applyEntity(alloc, cfg, entities.items[i]);
                }
            },
        }
    }
}
