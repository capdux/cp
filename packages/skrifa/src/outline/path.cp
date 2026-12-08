// Outline path commands, `OutlinePen` / `ToPathPen`, `AdjustedMetrics`,
// `DrawSettings`, `HintingMode`, and `Target`.
//
// Ported from `skrifa::outline::{pen, path, hint, metrics}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    BoundingBoxF32,
    PointF32,
} from "../../../font-types/src/index.cp";
import { Size, LocationRef } from "../instance.cp";

// ============================================================================
// OutlineGlyphFormat
// ============================================================================

/// Specifies the underlying outline format of a glyph collection.
pub enum OutlineGlyphFormat: u8 {
    /// TrueType quadratic outlines (`glyf` + `loca`).
    glyf,
    /// PostScript Type 2 cubic outlines (`CFF`).
    cff,
    /// PostScript CFF2 variable cubic outlines (`CFF2`).
    cff2,
    /// Variable Composite outlines (`VARC`).
    varc,
}

// ============================================================================
// PathCommand & OutlinePen (ToPathPen)
// ============================================================================

/// Discriminant for a 2D outline path command.
pub enum PathCommandKind: u8 {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close,
}

/// A single 2D path drawing command in floating-point coordinates.
pub struct PathCommand {
    kind: PathCommandKind,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,

    pub static fn makeMoveTo(x: f32, y: f32): PathCommand {
        return PathCommand { .kind = .MoveTo, .x0 = x, .y0 = y, .x1 = 0.0, .y1 = 0.0, .x2 = 0.0, .y2 = 0.0 };
    }

    pub static fn makeLineTo(x: f32, y: f32): PathCommand {
        return PathCommand { .kind = .LineTo, .x0 = x, .y0 = y, .x1 = 0.0, .y1 = 0.0, .x2 = 0.0, .y2 = 0.0 };
    }

    pub static fn makeQuadTo(cx: f32, cy: f32, x: f32, y: f32): PathCommand {
        return PathCommand { .kind = .QuadTo, .x0 = cx, .y0 = cy, .x1 = x, .y1 = y, .x2 = 0.0, .y2 = 0.0 };
    }

    pub static fn makeCurveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): PathCommand {
        return PathCommand { .kind = .CurveTo, .x0 = cx0, .y0 = cy0, .x1 = cx1, .y1 = cy1, .x2 = x, .y2 = y };
    }

    pub static fn makeClose(): PathCommand {
        return PathCommand { .kind = .Close, .x0 = 0.0, .y0 = 0.0, .x1 = 0.0, .y1 = 0.0, .x2 = 0.0, .y2 = 0.0 };
    }
}

/// Concrete outline pen that records `moveTo`, `lineTo`, `quadTo`, `curveTo`,
/// and `close` commands into an owned `ArrayListUnmanaged(PathCommand)` and
/// tracks bounding box and contour statistics.
pub struct OutlinePen {
    commands: std.ArrayListUnmanaged(PathCommand),
    allocator: std.mem.Allocator,
    hasPoints: bool,
    minX: f32,
    minY: f32,
    maxX: f32,
    maxY: f32,
    contourCount: usize,

    /// Creates a new empty `OutlinePen`.
    pub static fn init(allocator: std.mem.Allocator): OutlinePen {
        return OutlinePen {
            .commands = std.ArrayListUnmanaged(PathCommand).empty,
            .allocator = allocator,
            .hasPoints = false,
            .minX = 0.0,
            .minY = 0.0,
            .maxX = 0.0,
            .maxY = 0.0,
            .contourCount = 0,
        };
    }

    /// Releases recorded command buffer.
    pub fn deinit(*_) {
        _.commands.deinit(_.allocator);
    }

    /// Clears recorded commands and resets bounds while retaining capacity.
    pub fn clear(*_) {
        _.commands.clearRetainingCapacity();
        _.hasPoints = false;
        _.minX = 0.0;
        _.minY = 0.0;
        _.maxX = 0.0;
        _.maxY = 0.0;
        _.contourCount = 0;
    }

    fn expandBounds(*_, x: f32, y: f32) {
        if (!_.hasPoints) {
            _.minX = x;
            _.minY = y;
            _.maxX = x;
            _.maxY = y;
            _.hasPoints = true;
        } else {
            if (x < _.minX) _.minX = x;
            if (y < _.minY) _.minY = y;
            if (x > _.maxX) _.maxX = x;
            if (y > _.maxY) _.maxY = y;
        }
    }

    /// Begins a new subpath at `(x, y)`.
    pub fn moveTo(*_, x: f32, y: f32): void! {
        _.expandBounds(x, y);
        _.contourCount += 1;
        try _.commands.append(_.allocator, PathCommand.makeMoveTo(x, y));
    }

    /// Draws a straight line from the current point to `(x, y)`.
    pub fn lineTo(*_, x: f32, y: f32): void! {
        _.expandBounds(x, y);
        try _.commands.append(_.allocator, PathCommand.makeLineTo(x, y));
    }

    /// Draws a quadratic Bézier curve with control point `(cx, cy)` to `(x, y)`.
    pub fn quadTo(*_, cx: f32, cy: f32, x: f32, y: f32): void! {
        _.expandBounds(cx, cy);
        _.expandBounds(x, y);
        try _.commands.append(_.allocator, PathCommand.makeQuadTo(cx, cy, x, y));
    }

    /// Draws a cubic Bézier curve with control points `(cx0, cy0)`, `(cx1, cy1)` to `(x, y)`.
    pub fn curveTo(*_, cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): void! {
        _.expandBounds(cx0, cy0);
        _.expandBounds(cx1, cy1);
        _.expandBounds(x, y);
        try _.commands.append(_.allocator, PathCommand.makeCurveTo(cx0, cy0, cx1, cy1, x, y));
    }

    /// Closes the current subpath.
    pub fn close(*_): void! {
        try _.commands.append(_.allocator, PathCommand.makeClose());
    }

    /// Returns the slice of recorded `PathCommand`s.
    pub fn items(): []const PathCommand {
        return _.commands.items;
    }

    /// Returns the number of recorded commands.
    pub fn len(): usize {
        return _.commands.items.len;
    }

    /// Returns true if no commands have been recorded.
    pub fn isEmpty(): bool {
        return _.commands.items.len == 0;
    }

    /// Returns the number of contours (`moveTo` commands).
    pub fn contours(): usize {
        return _.contourCount;
    }

    /// Returns the control-point bounding box, or `null` if empty.
    pub fn bounds(): BoundingBoxF32? {
        if (!_.hasPoints) return null;
        return BoundingBoxF32 {
            .xMin = _.minX,
            .yMin = _.minY,
            .xMax = _.maxX,
            .yMax = _.maxY,
        };
    }

    /// Counts commands matching `kind`.
    pub fn countKind(kind: PathCommandKind): usize {
        let n: usize = 0;
        for (cmd of _.commands.items) {
            if (cmd.kind == kind) n += 1;
        }
        return n;
    }

    /// Formats the recorded path as an SVG path `d` attribute string.
    pub fn toSvgPath(allocator: std.mem.Allocator): ([]u8)! {
        let buf = std.ArrayListUnmanaged(u8).empty;
        errdefer buf.deinit(allocator);
        let tmp: [128]u8 = undefined;
        let first = true;
        for (cmd of _.commands.items) {
            if (!first) {
                try buf.append(allocator, ' ');
            }
            first = false;
            const part = switch (cmd.kind) {
                .MoveTo => std.fmt.bufPrint(&tmp, "M{d:.2},{d:.2}", .{ cmd.x0, cmd.y0 }) catch "",
                .LineTo => std.fmt.bufPrint(&tmp, "L{d:.2},{d:.2}", .{ cmd.x0, cmd.y0 }) catch "",
                .QuadTo => std.fmt.bufPrint(&tmp, "Q{d:.2},{d:.2} {d:.2},{d:.2}", .{ cmd.x0, cmd.y0, cmd.x1, cmd.y1 }) catch "",
                .CurveTo => std.fmt.bufPrint(&tmp, "C{d:.2},{d:.2} {d:.2},{d:.2} {d:.2},{d:.2}", .{ cmd.x0, cmd.y0, cmd.x1, cmd.y1, cmd.x2, cmd.y2 }) catch "",
                .Close => "Z",
            };
            try buf.appendSlice(allocator, part);
        }
        return buf.toOwnedSlice(allocator);
    }
}

/// Alias matching `skrifa::outline::ToPathPen`.
pub const ToPathPen = OutlinePen;

// ============================================================================
// AdjustedMetrics
// ============================================================================

/// Glyph metrics adjusted by outline scaling and hinting.
pub struct AdjustedMetrics {
    /// True if the underlying glyph contains TrueType bytecode instructions.
    hasTrueTypeInstructions: bool,
    /// Optional adjusted left side bearing (in pixels if scaled, or font units).
    lsb: f32?,
    /// Optional adjusted advance width (in pixels if scaled, or font units).
    advanceWidth: f32?,

    pub static fn defaultVal(): AdjustedMetrics {
        return AdjustedMetrics {
            .hasTrueTypeInstructions = false,
            .lsb = null,
            .advanceWidth = null,
        };
    }
}

// ============================================================================
// Hinting Configuration Types (`Target`, `SmoothMode`, `LcdLayout`, `Engine`,
// `HintingMode`, `DrawSettings`)
// ============================================================================

/// Subpixel orientation for LCD anti-aliasing targets.
pub enum LcdLayout: u8 {
    /// Horizontal RGB/BGR subpixels.
    horizontal,
    /// Vertical RGB/BGR subpixels.
    vertical,
}

/// Mode for anti-aliased ("smooth") hinting targets.
pub enum SmoothMode: u8 {
    /// Standard grayscale anti-aliasing (strong horizontal & vertical hinting).
    normal,
    /// Light hinting (vertical-only grid fitting, preserves horizontal metrics).
    light,
    /// LCD subpixel anti-aliasing.
    lcd,
    /// Vertical LCD subpixel anti-aliasing.
    verticalLcd,
}

/// Hinting target rasterization mode.
pub enum TargetKind: u8 {
    /// Monochrome (1-bit aliased) grid-fitting.
    mono,
    /// Smooth (anti-aliased) grid-fitting.
    smooth,
}

/// Target rendering mode for hinting.
pub struct Target {
    kind: TargetKind,
    smoothMode: SmoothMode,
    preserveLinearMetrics: bool,

    pub const MONO: Target = .{
        .kind = .mono,
        .smoothMode = .normal,
        .preserveLinearMetrics = false,
    };

    pub const SMOOTH_NORMAL: Target = .{
        .kind = .smooth,
        .smoothMode = .normal,
        .preserveLinearMetrics = false,
    };

    pub const SMOOTH_LIGHT: Target = .{
        .kind = .smooth,
        .smoothMode = .light,
        .preserveLinearMetrics = true,
    };

    pub const SMOOTH_LCD: Target = .{
        .kind = .smooth,
        .smoothMode = .lcd,
        .preserveLinearMetrics = false,
    };

    pub const SMOOTH_VERTICAL_LCD: Target = .{
        .kind = .smooth,
        .smoothMode = .verticalLcd,
        .preserveLinearMetrics = false,
    };

    pub static fn smooth(mode: SmoothMode, preserveLinear: bool): Target {
        return Target {
            .kind = .smooth,
            .smoothMode = mode,
            .preserveLinearMetrics = preserveLinear,
        };
    }

    pub fn isMono(): bool {
        return _.kind == .mono;
    }

    pub fn isLight(): bool {
        return _.kind == .smooth and _.smoothMode == .light;
    }

    pub fn isLcd(): bool {
        return _.kind == .smooth and (_.smoothMode == .lcd or _.smoothMode == .verticalLcd);
    }
}

/// Selects which hinting engine to use.
pub enum HintingEngine: u8 {
    /// Automatically choose native (TrueType/CFF) or autohinter.
    auto,
    /// Native font hinter (TrueType bytecode VM or CFF stem hinter).
    native,
    /// Built-in FreeType-compatible autohinter.
    autohint,
}

/// High-level hinting mode configuration.
pub enum HintingModeKind: u8 {
    /// No hinting (unhinted outline scaling).
    none,
    /// Strong hinting (full grid-fitting, native or autohint).
    strong,
    /// Smooth hinting with target configuration.
    smooth,
}

/// Hinting mode passed to `HintingInstance` and `DrawSettings`.
pub struct HintingMode {
    kind: HintingModeKind,
    target: Target,
    engine: HintingEngine,

    pub const NONE: HintingMode = .{
        .kind = .none,
        .target = Target.SMOOTH_NORMAL,
        .engine = .native,
    };

    pub const STRONG: HintingMode = .{
        .kind = .strong,
        .target = Target.MONO,
        .engine = .native,
    };

    pub const SMOOTH_NORMAL: HintingMode = .{
        .kind = .smooth,
        .target = Target.SMOOTH_NORMAL,
        .engine = .native,
    };

    pub const SMOOTH_LIGHT: HintingMode = .{
        .kind = .smooth,
        .target = Target.SMOOTH_LIGHT,
        .engine = .autohint,
    };

    pub static fn smoothWith(target: Target, engine: HintingEngine): HintingMode {
        return HintingMode {
            .kind = .smooth,
            .target = target,
            .engine = engine,
        };
    }

    pub fn isHinted(): bool {
        return _.kind != .none;
    }
}

/// Settings for drawing a glyph outline (`Size`, `LocationRef`, `HintingMode`).
pub struct DrawSettings {
    size: Size,
    location: LocationRef,
    hinting: HintingMode,

    /// Unhinted draw settings at `size` and `location`.
    pub static fn unhinted(size: Size, location: LocationRef): DrawSettings {
        return DrawSettings {
            .size = size,
            .location = location,
            .hinting = HintingMode.NONE,
        };
    }

    /// Hinted draw settings at `size`, `location`, and `mode`.
    pub static fn hinted(size: Size, location: LocationRef, mode: HintingMode): DrawSettings {
        return DrawSettings {
            .size = size,
            .location = location,
            .hinting = mode,
        };
    }
}
