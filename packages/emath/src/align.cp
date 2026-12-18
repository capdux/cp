// packages/emath/src/align.cp — 1D and 2D alignment enums/structs (emath::Align, emath::Align2)
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rangef } from "./range.cp";
import { Rect } from "./rect.cp";

/// Left/Center/Right or Top/Center/Bottom alignment for e.g. anchors and layouts.
pub enum Align {
    /// Left or Top.
    Min,
    /// Horizontal or vertical center.
    Center,
    /// Right or Bottom.
    Max,

    pub const LEFT: Align = .Min;
    pub const RIGHT: Align = .Max;
    pub const TOP: Align = .Min;
    pub const BOTTOM: Align = .Max;

    /// Convert to normalized factor: `Min -> 0.0`, `Center -> 0.5`, `Max -> 1.0`.
    pub fn toFactor(): f32 {
        return switch (_) {
            .Min => 0.0,
            .Center => 0.5,
            .Max => 1.0,
        };
    }

    /// Convert to signed direction: `Min -> -1.0`, `Center -> 0.0`, `Max -> +1.0`.
    pub fn toSign(): f32 {
        return switch (_) {
            .Min => -1.0,
            .Center => 0.0,
            .Max => 1.0,
        };
    }

    /// Flip `Min <-> Max`, leaving `Center` unchanged.
    pub fn flip(): Align {
        return switch (_) {
            .Min => .Max,
            .Center => .Center,
            .Max => .Min,
        };
    }

    /// Align a 1D `size` inside a `range`.
    pub fn alignSizeWithinRange(size_v: f32, range: Rangef): Rangef {
        return switch (_) {
            .Min => Rangef{ .min = range.min, .max = range.min + size_v },
            .Center => Rangef.fromCenterSpan(range.center(), size_v),
            .Max => Rangef{ .min = range.max - size_v, .max = range.max },
        };
    }

    /// Position along `range` corresponding to this alignment.
    pub fn posInRange(range: Rangef): f32 {
        return switch (_) {
            .Min => range.min,
            .Center => range.center(),
            .Max => range.max,
        };
    }

    /// Upstream alias for `flip()`.
    pub fn flipped(): Align {
        return _.flip();
    }

    /// Construct from normalized factor: `< 0.25 => Min`, `> 0.75 => Max`, else `Center`.
    pub static fn fromFactor(f: f32): Align {
        if (f < 0.25) return .Min;
        if (f > 0.75) return .Max;
        return .Center;
    }

    pub fn isMin(): bool { return _ == .Min; }
    pub fn isCenter(): bool { return _ == .Center; }
    pub fn isMax(): bool { return _ == .Max; }

    /// Return human-readable name.
    pub fn name(): []const u8 {
        return switch (_) {
            .Min => "Min",
            .Center => "Center",
            .Max => "Max",
        };
    }
}

/// 2D alignment (`[x, y]`), matching `emath::Align2`.
pub struct Align2 {
    pub x_align: Align = .Min,
    pub y_align: Align = .Min,

    pub const LEFT_TOP: Align2 = Align2{ .x_align = .Min, .y_align = .Min };
    pub const CENTER_TOP: Align2 = Align2{ .x_align = .Center, .y_align = .Min };
    pub const RIGHT_TOP: Align2 = Align2{ .x_align = .Max, .y_align = .Min };

    pub const LEFT_CENTER: Align2 = Align2{ .x_align = .Min, .y_align = .Center };
    pub const CENTER_CENTER: Align2 = Align2{ .x_align = .Center, .y_align = .Center };
    pub const RIGHT_CENTER: Align2 = Align2{ .x_align = .Max, .y_align = .Center };

    pub const LEFT_BOTTOM: Align2 = Align2{ .x_align = .Min, .y_align = .Max };
    pub const CENTER_BOTTOM: Align2 = Align2{ .x_align = .Center, .y_align = .Max };
    pub const RIGHT_BOTTOM: Align2 = Align2{ .x_align = .Max, .y_align = .Max };

    pub static fn init(xa: Align, ya: Align): Align2 {
        return Align2{ .x_align = xa, .y_align = ya };
    }

    pub fn x(): Align { return _.x_align; }
    pub fn y(): Align { return _.y_align; }

    pub fn eq(other: Align2): bool {
        return _.x_align == other.x_align and _.y_align == other.y_align;
    }

    /// Signed offset direction `(-1..=+1, -1..=+1)`.
    pub fn toSign(): Vec2 {
        return Vec2{
            .x = _.x_align.toSign(),
            .y = _.y_align.toSign(),
        };
    }

    /// Normalized factor `(0..=1, 0..=1)`.
    pub fn toFactor(): Vec2 {
        return Vec2{
            .x = _.x_align.toFactor(),
            .y = _.y_align.toFactor(),
        };
    }

    /// Flip both axes.
    pub fn flip(): Align2 {
        return Align2{
            .x_align = _.x_align.flip(),
            .y_align = _.y_align.flip(),
        };
    }

    /// Flip horizontal axis only.
    pub fn flipX(): Align2 {
        return Align2{
            .x_align = _.x_align.flip(),
            .y_align = _.y_align,
        };
    }

    /// Flip vertical axis only.
    pub fn flipY(): Align2 {
        return Align2{
            .x_align = _.x_align,
            .y_align = _.y_align.flip(),
        };
    }

    /// Anchor a rectangle of `size` at `pos` such that `pos` lies at this alignment of the returned rect.
    pub fn anchorSize(pos: Pos2, size_v: Vec2): Rect {
        const x_min = switch (_.x_align) {
            .Min => pos.x,
            .Center => pos.x - 0.5 * size_v.x,
            .Max => pos.x - size_v.x,
        };
        const y_min = switch (_.y_align) {
            .Min => pos.y,
            .Center => pos.y - 0.5 * size_v.y,
            .Max => pos.y - size_v.y,
        };
        return Rect.fromMinSize(Pos2{ .x = x_min, .y = y_min }, size_v);
    }

    /// Translate `rect` so that its anchor point is placed at `(0, 0)` offset by `rect.min`.
    pub fn anchorRect(rect: Rect): Rect {
        return _.anchorSize(rect.min, rect.size());
    }

    /// Align a `size_v` rectangle inside `frame`.
    pub fn alignSizeWithinRect(size_v: Vec2, frame: Rect): Rect {
        const xr = _.x_align.alignSizeWithinRange(size_v.x, frame.xRange());
        const yr = _.y_align.alignSizeWithinRange(size_v.y, frame.yRange());
        return Rect.fromXYRanges(xr, yr);
    }

    /// Returns the point on `rect` corresponding to this alignment.
    pub fn posInRect(rect: Rect): Pos2 {
        return Pos2{
            .x = _.x_align.posInRange(rect.xRange()),
            .y = _.y_align.posInRange(rect.yRange()),
        };
    }

    /// All 9 canonical 2D alignments.
    pub const ALL: [9]Align2 = [9]Align2{
        Align2.LEFT_TOP,
        Align2.CENTER_TOP,
        Align2.RIGHT_TOP,
        Align2.LEFT_CENTER,
        Align2.CENTER_CENTER,
        Align2.RIGHT_CENTER,
        Align2.LEFT_BOTTOM,
        Align2.CENTER_BOTTOM,
        Align2.RIGHT_BOTTOM,
    };

    /// Upstream alias for `init(xa, ya)`.
    pub static fn new(xa: Align, ya: Align): Align2 {
        return Align2{ .x_align = xa, .y_align = ya };
    }

    /// Construct from `[x, y]` array.
    pub static fn fromArray(arr: [2]Align): Align2 {
        return Align2{ .x_align = arr[0], .y_align = arr[1] };
    }

    /// Convert to `[x, y]` array.
    pub fn toArray(): [2]Align {
        return [_.x_align, _.y_align];
    }

    /// Return a copy with horizontal alignment replaced (`Align2::with_x`).
    pub fn withX(xa: Align): Align2 {
        return Align2{ .x_align = xa, .y_align = _.y_align };
    }

    /// Return a copy with vertical alignment replaced (`Align2::with_y`).
    pub fn withY(ya: Align): Align2 {
        return Align2{ .x_align = _.x_align, .y_align = ya };
    }

    /// Mutate horizontal alignment in place (`Align2::set_x`).
    pub fn setX(*_, xa: Align) {
        _.x_align = xa;
    }

    /// Mutate vertical alignment in place (`Align2::set_y`).
    pub fn setY(*_, ya: Align) {
        _.y_align = ya;
    }

    /// Upstream alias for `flip()`.
    pub fn flipped(): Align2 {
        return _.flip();
    }

    /// Upstream alias for `flipX()`.
    pub fn flippedX(): Align2 {
        return _.flipX();
    }

    /// Upstream alias for `flipY()`.
    pub fn flippedY(): Align2 {
        return _.flipY();
    }

    /// True if both axes are `.Center`.
    pub fn isCentered(): bool {
        return _.x_align == .Center and _.y_align == .Center;
    }

    /// True if neither axis is `.Center` (one of the 4 corners).
    pub fn isCorner(): bool {
        return _.x_align != .Center and _.y_align != .Center;
    }

    /// True if exactly one axis is `.Center` (one of the 4 edge midpoints).
    pub fn isEdge(): bool {
        return (_.x_align == .Center) != (_.y_align == .Center);
    }

    /// Human-readable alignment name (e.g. `"LEFT_TOP"`, `"CENTER_CENTER"`).
    pub fn name(): []const u8 {
        if (_.eq(Align2.LEFT_TOP)) return "LEFT_TOP";
        if (_.eq(Align2.CENTER_TOP)) return "CENTER_TOP";
        if (_.eq(Align2.RIGHT_TOP)) return "RIGHT_TOP";
        if (_.eq(Align2.LEFT_CENTER)) return "LEFT_CENTER";
        if (_.eq(Align2.CENTER_CENTER)) return "CENTER_CENTER";
        if (_.eq(Align2.RIGHT_CENTER)) return "RIGHT_CENTER";
        if (_.eq(Align2.LEFT_BOTTOM)) return "LEFT_BOTTOM";
        if (_.eq(Align2.CENTER_BOTTOM)) return "CENTER_BOTTOM";
        return "RIGHT_BOTTOM";
    }
}

/// Center a rectangle of `size_v` inside `frame` (`emath::center_size_in_rect`).
pub fn centerSizeInRect(size_v: Vec2, frame: Rect): Rect {
    return Align2.CENTER_CENTER.alignSizeWithinRect(size_v, frame);
}
