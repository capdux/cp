// Core configuration value types for `papergrid`:
// `AlignmentHorizontal`, `AlignmentVertical`, `Position`, `Entity`, `EntityIterator`,
// `Indent`, `Offset`, `Formatting`, `Sides`, `Border`, `Borders`, `HorizontalLine`, `VerticalLine`.
// Ported from `papergrid/src/config/{alignment,border,borders,entity,formatting,horizontal_line,indent,offset,position,sides,vertical_line}.rs`.

const std = @import("std");
import { ANSIBuf, ANSIStr } from "./ansi.cp";

/// Horizontal alignment of cell content.
/// Mirrors `papergrid::config::AlignmentHorizontal`.
pub enum AlignmentHorizontal {
    Center,
    Left,
    Right,

    pub static fn default(): AlignmentHorizontal {
        return AlignmentHorizontal.Left;
    }

    pub fn eql(other: AlignmentHorizontal): bool {
        return _ == other;
    }
}

/// Vertical alignment of cell content.
/// Mirrors `papergrid::config::AlignmentVertical`.
pub enum AlignmentVertical {
    Center,
    Top,
    Bottom,

    pub static fn default(): AlignmentVertical {
        return AlignmentVertical.Top;
    }

    pub fn eql(other: AlignmentVertical): bool {
        return _ == other;
    }
}

/// A `(row, col)` position on a grid.
/// Mirrors `papergrid::config::Position`.
pub struct Position {
    pub row: usize = 0,
    pub col: usize = 0,

    /// Creates a new `Position`.
    pub static fn init(row: usize, col: usize): Position {
        return Position { row: row, col: col };
    }

    /// Creates a default `Position(0, 0)`.
    pub static fn default(): Position {
        return Position { row: 0, col: 0 };
    }

    /// Checks whether this position has an intersection with `point`.
    pub fn hasIntersection(point: Position): bool {
        return _.row >= point.row || _.col >= point.col;
    }

    /// Checks whether this position strictly covers `point`.
    pub fn hasCoverage(point: Position): bool {
        return _.row > point.row && _.col > point.col;
    }

    /// Returns a new `Position` offset by `(d_row, d_col)`.
    pub fn add(d_row: usize, d_col: usize): Position {
        return Position.init(_.row + d_row, _.col + d_col);
    }

    /// Returns a new `Position` offset by `other`.
    pub fn addPos(other: Position): Position {
        return Position.init(_.row + other.row, _.col + other.col);
    }

    /// Returns a new `Position` subtracting `(d_row, d_col)`.
    pub fn sub(d_row: usize, d_col: usize): Position {
        return Position.init(_.row - d_row, _.col - d_col);
    }

    /// Returns a new `Position` subtracting `other`.
    pub fn subPos(other: Position): Position {
        return Position.init(_.row - other.row, _.col - other.col);
    }

    /// Mutates this position by adding `(d_row, d_col)`.
    pub fn addAssign(*_, d_row: usize, d_col: usize) {
        _.row += d_row;
        _.col += d_col;
    }

    /// Mutates this position by subtracting `(d_row, d_col)`.
    pub fn subAssign(*_, d_row: usize, d_col: usize) {
        _.row -= d_row;
        _.col -= d_col;
    }

    /// Equality check.
    pub fn eql(other: Position): bool {
        return _.row == other.row && _.col == other.col;
    }

    /// Lexicographical comparison (row first, then col).
    pub fn order(other: Position): std.math.Order {
        if (_.row < other.row) return .lt;
        if (_.row > other.row) return .gt;
        if (_.col < other.col) return .lt;
        if (_.col > other.col) return .gt;
        return .eq;
    }

    /// Converts this `Position` to an `Entity.cell`.
    pub fn toEntity(): Entity {
        return Entity.cell(_.row, _.col);
    }
}

/// Tag for `Entity`.
pub enum EntityTag {
    Global,
    Column,
    Row,
    Cell,
}

/// Represents a set of cells on a grid: `Global`, `Column(col)`, `Row(row)`, or `Cell(Position)`.
/// Mirrors `papergrid::config::Entity`.
pub const Entity = union(EntityTag) {
    Global: u8,
    Column: usize,
    Row: usize,
    Cell: Position,

    pub static fn global(): Entity {
        return Entity { .Global = 0 };
    }

    pub static fn column(col: usize): Entity {
        return Entity { .Column = col };
    }

    pub static fn row(r: usize): Entity {
        return Entity { .Row = r };
    }

    pub static fn cell(r: usize, c: usize): Entity {
        return Entity { .Cell = Position.init(r, c) };
    }

    pub static fn fromPosition(pos: Position): Entity {
        return Entity { .Cell = pos };
    }

    /// Iterates over all cell positions covered by this entity within `(count_rows, count_cols)`.
    pub fn iter(count_rows: usize, count_cols: usize): EntityIterator {
        return EntityIterator.init(_, count_rows, count_cols);
    }

    pub fn eql(other: Entity): bool {
        return switch (_) {
            .Global => other == .Global,
            .Column => |c| switch (other) {
                .Column => |oc| c == oc,
                else => false,
            },
            .Row => |r| switch (other) {
                .Row => |orow| r == orow,
                else => false,
            },
            .Cell => |p| switch (other) {
                .Cell => |op| p.eql(op),
                else => false,
            },
        };
    }
};

/// Iterator over cell positions covered by an `Entity`.
/// Mirrors `papergrid::config::EntityIterator`.
pub struct EntityIterator {
    pub entity: Entity,
    pub count_rows: usize,
    pub count_cols: usize,
    pub i: usize = 0,
    pub j: usize = 0,

    pub static fn init(entity: Entity, count_rows: usize, count_cols: usize): EntityIterator {
        return EntityIterator {
            entity: entity,
            count_rows: count_rows,
            count_cols: count_cols,
            i: 0,
            j: 0,
        };
    }

    pub fn next(*_): Position? {
        if (_.count_rows == 0 || _.count_cols == 0) {
            return null;
        }
        return switch (_.entity) {
            .Cell => |p| blk: {
                _.count_rows = 0;
                _.count_cols = 0;
                break :blk p;
            },
            .Column => |col| blk: {
                if (_.i >= _.count_rows) {
                    break :blk null;
                }
                const cur_i = _.i;
                _.i += 1;
                break :blk Position.init(cur_i, col);
            },
            .Row => |r| blk: {
                if (_.j >= _.count_cols) {
                    break :blk null;
                }
                const cur_j = _.j;
                _.j += 1;
                break :blk Position.init(r, cur_j);
            },
            .Global => blk: {
                if (_.j >= _.count_cols) {
                    _.j = 0;
                    _.i += 1;
                    if (_.i >= _.count_rows) {
                        break :blk null;
                    }
                }
                const cur_j = _.j;
                _.j += 1;
                break :blk Position.init(_.i, cur_j);
            },
        };
    }
}

/// Represents a filled space with a character and repeat count.
/// Mirrors `papergrid::config::Indent`.
pub struct Indent {
    pub fill: u21 = ' ',
    pub size: usize = 0,

    /// Creates a new `Indent` with `size` repetitions of `fill`.
    pub static fn init(size: usize, fill: u21): Indent {
        return Indent { fill: fill, size: size };
    }

    /// Creates a new `Indent` filled with ASCII space `' '`.
    pub static fn spaced(size: usize): Indent {
        return Indent { fill: ' ', size: size };
    }

    /// Creates a zero-sized `Indent`.
    pub static fn zero(): Indent {
        return Indent { fill: ' ', size: 0 };
    }

    /// Default `Indent` (size 0, fill `' '`).
    pub static fn default(): Indent {
        return Indent.zero();
    }

    /// Returns `true` if `size == 0`.
    pub fn isEmpty(): bool {
        return _.size == 0;
    }

    pub fn eql(other: Indent): bool {
        return _.size == other.size && _.fill == other.fill;
    }
}

/// Tag for `Offset`.
pub enum OffsetTag {
    Start,
    End,
}

/// Represents an offset from the start or end of a line/margin.
/// Mirrors `papergrid::config::Offset`.
pub const Offset = union(OffsetTag) {
    Start: usize,
    End: usize,

    pub static fn start(n: usize): Offset {
        return Offset { .Start = n };
    }

    pub static fn end(n: usize): Offset {
        return Offset { .End = n };
    }

    pub static fn default(): Offset {
        return Offset { .Start = 0 };
    }

    /// Converts a signed integer to `Offset` (positive => `Start`, non-positive => `End`).
    pub static fn fromSigned(value: isize): Offset {
        if (value > 0) {
            return Offset { .Start = @intCast(value) };
        }
        return Offset { .End = @intCast(-value) };
    }

    /// Converts an unsigned integer to `Offset.Start`.
    pub static fn fromUnsigned(value: usize): Offset {
        return Offset { .Start = value };
    }

    pub fn eql(other: Offset): bool {
        return switch (_) {
            .Start => |a| switch (other) {
                .Start => |b| a == b,
                else => false,
            },
            .End => |a| switch (other) {
                .End => |b| a == b,
                else => false,
            },
        };
    }
};

/// Cell text formatting flags.
/// Mirrors `papergrid::config::Formatting`.
pub struct Formatting {
    pub horizontal_trim: bool = false,
    pub vertical_trim: bool = false,
    pub allow_lines_alignment: bool = false,

    pub static fn init(horizontal_trim: bool, vertical_trim: bool, lines_alignment: bool): Formatting {
        return Formatting {
            horizontal_trim: horizontal_trim,
            vertical_trim: vertical_trim,
            allow_lines_alignment: lines_alignment,
        };
    }

    pub static fn default(): Formatting {
        return Formatting {};
    }

    pub fn eql(other: Formatting): bool {
        return _.horizontal_trim == other.horizontal_trim &&
            _.vertical_trim == other.vertical_trim &&
            _.allow_lines_alignment == other.allow_lines_alignment;
    }
}

/// Generic 4-sided container (`top`, `bottom`, `left`, `right`).
/// Mirrors `papergrid::config::Sides<T>`.
pub fn Sides(comptime T: type): type {
    return struct {
        pub top: T,
        pub bottom: T,
        pub left: T,
        pub right: T,

        const Self = @This();

        /// Constructs a `Sides` from `(left, right, top, bottom)`.
        pub static fn init(left: T, right: T, top: T, bottom: T): Self {
            return Self {
                top: top,
                bottom: bottom,
                left: left,
                right: right,
            };
        }

        /// Constructs a `Sides` with all four sides set to `value`.
        pub static fn filled(value: T): Self {
            return Self.init(value, value, value, value);
        }
    };
}

/// Concrete 4-sided `Indent` (used for padding and margins).
pub struct SidesIndent {
    pub top: Indent = Indent.zero(),
    pub bottom: Indent = Indent.zero(),
    pub left: Indent = Indent.zero(),
    pub right: Indent = Indent.zero(),

    pub static fn init(left: Indent, right: Indent, top: Indent, bottom: Indent): SidesIndent {
        return SidesIndent {
            top: top,
            bottom: bottom,
            left: left,
            right: right,
        };
    }

    pub static fn filled(value: Indent): SidesIndent {
        return SidesIndent.init(value, value, value, value);
    }

    pub static fn zero(): SidesIndent {
        return SidesIndent.filled(Indent.zero());
    }

    pub static fn default(): SidesIndent {
        return SidesIndent.zero();
    }

    pub fn isEmpty(): bool {
        return _.left.isEmpty() && _.right.isEmpty() && _.top.isEmpty() && _.bottom.isEmpty();
    }

    pub fn eql(other: SidesIndent): bool {
        return _.left.eql(other.left) &&
            _.right.eql(other.right) &&
            _.top.eql(other.top) &&
            _.bottom.eql(other.bottom);
    }
}

/// Concrete 4-sided `Offset` (used for margin offsets).
pub struct SidesOffset {
    pub top: Offset = Offset.default(),
    pub bottom: Offset = Offset.default(),
    pub left: Offset = Offset.default(),
    pub right: Offset = Offset.default(),

    pub static fn init(left: Offset, right: Offset, top: Offset, bottom: Offset): SidesOffset {
        return SidesOffset {
            top: top,
            bottom: bottom,
            left: left,
            right: right,
        };
    }

    pub static fn filled(value: Offset): SidesOffset {
        return SidesOffset.init(value, value, value, value);
    }

    pub static fn default(): SidesOffset {
        return SidesOffset.filled(Offset.default());
    }

    pub fn eql(other: SidesOffset): bool {
        return _.left.eql(other.left) &&
            _.right.eql(other.right) &&
            _.top.eql(other.top) &&
            _.bottom.eql(other.bottom);
    }
}

/// Concrete 4-sided `ANSIStr` (used by `CompactConfig`).
pub struct SidesAnsiStr {
    pub top: ANSIStr = ANSIStr.empty(),
    pub bottom: ANSIStr = ANSIStr.empty(),
    pub left: ANSIStr = ANSIStr.empty(),
    pub right: ANSIStr = ANSIStr.empty(),

    pub static fn init(left: ANSIStr, right: ANSIStr, top: ANSIStr, bottom: ANSIStr): SidesAnsiStr {
        return SidesAnsiStr {
            top: top,
            bottom: bottom,
            left: left,
            right: right,
        };
    }

    pub static fn filled(value: ANSIStr): SidesAnsiStr {
        return SidesAnsiStr.init(value, value, value, value);
    }

    pub static fn empty(): SidesAnsiStr {
        return SidesAnsiStr.filled(ANSIStr.empty());
    }

    pub fn isEmpty(): bool {
        return _.left.isEmpty() && _.right.isEmpty() && _.top.isEmpty() && _.bottom.isEmpty();
    }

    pub fn eql(other: SidesAnsiStr): bool {
        return _.left.eql(other.left) &&
            _.right.eql(other.right) &&
            _.top.eql(other.top) &&
            _.bottom.eql(other.bottom);
    }
}

/// Concrete 4-sided `ANSIBuf?` (used by `SpannedConfig` for padding/margin colors).
pub struct SidesOptAnsiBuf {
    pub top: ANSIBuf? = null,
    pub bottom: ANSIBuf? = null,
    pub left: ANSIBuf? = null,
    pub right: ANSIBuf? = null,

    pub static fn init(left: ANSIBuf?, right: ANSIBuf?, top: ANSIBuf?, bottom: ANSIBuf?): SidesOptAnsiBuf {
        return SidesOptAnsiBuf {
            top: top,
            bottom: bottom,
            left: left,
            right: right,
        };
    }

    pub static fn empty(): SidesOptAnsiBuf {
        return SidesOptAnsiBuf {};
    }

    pub static fn default(): SidesOptAnsiBuf {
        return SidesOptAnsiBuf {};
    }

    pub fn isEmpty(): bool {
        return _.left == null && _.right == null && _.top == null && _.bottom == null;
    }

    pub fn clone(alloc: std.mem.Allocator): !SidesOptAnsiBuf {
        let res = SidesOptAnsiBuf.empty();
        errdefer res.deinit(alloc);
        if (c := _.left) {
            res.left = try c.clone(alloc);
        }
        if (c := _.right) {
            res.right = try c.clone(alloc);
        }
        if (c := _.top) {
            res.top = try c.clone(alloc);
        }
        if (c := _.bottom) {
            res.bottom = try c.clone(alloc);
        }
        return res;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.left != null) {
            _.left.?.deinit(alloc);
            _.left = null;
        }
        if (_.right != null) {
            _.right.?.deinit(alloc);
            _.right = null;
        }
        if (_.top != null) {
            _.top.?.deinit(alloc);
            _.top = null;
        }
        if (_.bottom != null) {
            _.bottom.?.deinit(alloc);
            _.bottom = null;
        }
    }
}

/// Generic single-cell border representation (4 sides + 4 corners).
/// Mirrors `papergrid::config::Border<T>`.
pub fn Border(comptime T: type): type {
    return struct {
        pub top: T? = null,
        pub bottom: T? = null,
        pub left: T? = null,
        pub right: T? = null,
        pub left_top_corner: T? = null,
        pub left_bottom_corner: T? = null,
        pub right_top_corner: T? = null,
        pub right_bottom_corner: T? = null,

        const Self = @This();

        /// Constructs a `Border` with all 8 optional components.
        pub static fn init(
            top: T?,
            bottom: T?,
            left: T?,
            right: T?,
            left_top_corner: T?,
            left_bottom_corner: T?,
            right_top_corner: T?,
            right_bottom_corner: T?,
        ): Self {
            return Self {
                top: top,
                bottom: bottom,
                left: left,
                right: right,
                left_top_corner: left_top_corner,
                left_bottom_corner: left_bottom_corner,
                right_top_corner: right_top_corner,
                right_bottom_corner: right_bottom_corner,
            };
        }

        /// Constructs a `Border` with all 8 components populated.
        pub static fn full(
            top: T,
            bottom: T,
            left: T,
            right: T,
            top_left: T,
            top_right: T,
            bottom_left: T,
            bottom_right: T,
        ): Self {
            return Self.init(
                top,
                bottom,
                left,
                right,
                top_left,
                bottom_left,
                top_right,
                bottom_right,
            );
        }

        /// Constructs a `Border` with all 8 components set to `c`.
        pub static fn filled(c: T): Self {
            return Self.full(c, c, c, c, c, c, c, c);
        }

        /// Constructs an empty `Border` with all components set to `null`.
        pub static fn empty(): Self {
            return Self {};
        }

        /// Returns `true` if no side or corner is set.
        pub fn isEmpty(): bool {
            return _.top == null &&
                _.left_top_corner == null &&
                _.right_top_corner == null &&
                _.bottom == null &&
                _.left_bottom_corner == null &&
                _.right_bottom_corner == null &&
                _.left == null &&
                _.right == null;
        }

        /// Returns `true` if anything is set on the top edge.
        pub fn hasTop(): bool {
            return _.top != null || _.left_top_corner != null || _.right_top_corner != null;
        }

        /// Returns `true` if anything is set on the bottom edge.
        pub fn hasBottom(): bool {
            return _.bottom != null || _.left_bottom_corner != null || _.right_bottom_corner != null;
        }

        /// Returns `true` if anything is set on the left edge.
        pub fn hasLeft(): bool {
            return _.left != null || _.left_top_corner != null || _.left_bottom_corner != null;
        }

        /// Returns `true` if anything is set on the right edge.
        pub fn hasRight(): bool {
            return _.right != null || _.right_top_corner != null || _.right_bottom_corner != null;
        }
    };
}

/// Concrete `Border(u21)` alias.
pub type BorderChar = Border(u21);

/// Concrete `Border(ANSIBuf)` alias.
pub type BorderAnsiBuf = Border(ANSIBuf);

/// Concrete `Border(ANSIStr)` alias.
pub type BorderAnsiStr = Border(ANSIStr);

/// Generic table frame borders with horizontal/vertical split lines and intersections.
/// Mirrors `papergrid::config::Borders<T>`.
pub fn Borders(comptime T: type): type {
    return struct {
        pub top: T? = null,
        pub top_left: T? = null,
        pub top_right: T? = null,
        pub top_intersection: T? = null,

        pub bottom: T? = null,
        pub bottom_left: T? = null,
        pub bottom_right: T? = null,
        pub bottom_intersection: T? = null,

        pub horizontal: T? = null,
        pub vertical: T? = null,
        pub intersection: T? = null,

        pub left: T? = null,
        pub left_intersection: T? = null,

        pub right: T? = null,
        pub right_intersection: T? = null,

        const Self = @This();

        /// Returns empty borders.
        pub static fn empty(): Self {
            return Self {};
        }

        /// Returns borders filled with `val` on all 15 positions.
        pub static fn filled(val: T): Self {
            return Self {
                top: val,
                top_left: val,
                top_right: val,
                top_intersection: val,
                bottom: val,
                bottom_left: val,
                bottom_right: val,
                bottom_intersection: val,
                horizontal: val,
                vertical: val,
                intersection: val,
                left: val,
                left_intersection: val,
                right: val,
                right_intersection: val,
            };
        }

        /// Returns `true` if no border character/value is set.
        pub fn isEmpty(): bool {
            return _.top == null &&
                _.top_left == null &&
                _.top_right == null &&
                _.top_intersection == null &&
                _.bottom == null &&
                _.bottom_left == null &&
                _.bottom_right == null &&
                _.bottom_intersection == null &&
                _.horizontal == null &&
                _.left == null &&
                _.right == null &&
                _.vertical == null &&
                _.left_intersection == null &&
                _.right_intersection == null &&
                _.intersection == null;
        }

        /// Returns `true` if any left frame border is set.
        pub fn hasLeft(): bool {
            return _.left != null || _.left_intersection != null || _.top_left != null || _.bottom_left != null;
        }

        /// Returns `true` if any right frame border is set.
        pub fn hasRight(): bool {
            return _.right != null || _.right_intersection != null || _.top_right != null || _.bottom_right != null;
        }

        /// Returns `true` if any top frame border is set.
        pub fn hasTop(): bool {
            return _.top != null || _.top_intersection != null || _.top_left != null || _.top_right != null;
        }

        /// Returns `true` if any bottom frame border is set.
        pub fn hasBottom(): bool {
            return _.bottom != null || _.bottom_intersection != null || _.bottom_left != null || _.bottom_right != null;
        }

        /// Returns `true` if any inner horizontal border is set.
        pub fn hasHorizontal(): bool {
            return _.horizontal != null || _.left_intersection != null || _.right_intersection != null || _.intersection != null;
        }

        /// Returns `true` if any inner vertical border is set.
        pub fn hasVertical(): bool {
            return _.intersection != null || _.vertical != null || _.top_intersection != null || _.bottom_intersection != null;
        }
    };
}

/// Concrete `Borders(u21)` alias.
pub type BordersChar = Borders(u21);

/// Concrete `Borders(ANSIStr)` alias.
pub type BordersAnsiStr = Borders(ANSIStr);

/// Concrete `Borders(ANSIBuf)` alias.
pub type BordersAnsiBuf = Borders(ANSIBuf);

/// Helper to create standard ASCII borders (`+`, `-`, `|`).
pub fn asciiBorders(): BordersChar {
    return BordersChar {
        top: '-',
        top_left: '+',
        top_right: '+',
        top_intersection: '+',
        bottom: '-',
        bottom_left: '+',
        bottom_right: '+',
        bottom_intersection: '+',
        horizontal: '-',
        vertical: '|',
        intersection: '+',
        left: '|',
        left_intersection: '+',
        right: '|',
        right_intersection: '+',
    };
}

/// Helper to create modern Unicode box-drawing borders (`┌─┬┐`, `│`, `├─┼┤`, `└─┴┘`).
pub fn modernBorders(): BordersChar {
    return BordersChar {
        top: '─',
        top_left: '┌',
        top_right: '┐',
        top_intersection: '┬',
        bottom: '─',
        bottom_left: '└',
        bottom_right: '┘',
        bottom_intersection: '┴',
        horizontal: '─',
        vertical: '│',
        intersection: '┼',
        left: '│',
        left_intersection: '├',
        right: '│',
        right_intersection: '┤',
    };
}

/// Generic custom horizontal border line.
/// Mirrors `papergrid::config::HorizontalLine<T>`.
pub fn HorizontalLine(comptime T: type): type {
    return struct {
        pub main: T? = null,
        pub intersection: T? = null,
        pub left: T? = null,
        pub right: T? = null,

        const Self = @This();

        pub static fn init(main: T?, intersection: T?, left: T?, right: T?): Self {
            return Self {
                main: main,
                intersection: intersection,
                left: left,
                right: right,
            };
        }

        pub static fn full(main: T, intersection: T, left: T, right: T): Self {
            return Self.init(main, intersection, left, right);
        }

        pub static fn filled(val: T): Self {
            return Self.full(val, val, val, val);
        }

        pub static fn empty(): Self {
            return Self {};
        }

        pub fn isEmpty(): bool {
            return _.main == null && _.intersection == null && _.left == null && _.right == null;
        }
    };
}

/// Concrete `HorizontalLine(u21)` alias.
pub type HorizontalLineChar = HorizontalLine(u21);

/// Concrete `HorizontalLine(ANSIStr)` alias.
pub type HorizontalLineAnsiStr = HorizontalLine(ANSIStr);

/// Concrete `HorizontalLine(ANSIBuf)` alias.
pub type HorizontalLineAnsiBuf = HorizontalLine(ANSIBuf);

/// Generic custom vertical border line.
/// Mirrors `papergrid::config::VerticalLine<T>`.
pub fn VerticalLine(comptime T: type): type {
    return struct {
        pub main: T? = null,
        pub intersection: T? = null,
        pub top: T? = null,
        pub bottom: T? = null,

        const Self = @This();

        pub static fn init(main: T?, intersection: T?, top: T?, bottom: T?): Self {
            return Self {
                main: main,
                intersection: intersection,
                top: top,
                bottom: bottom,
            };
        }

        pub static fn full(main: T, intersection: T, top: T, bottom: T): Self {
            return Self.init(main, intersection, top, bottom);
        }

        pub static fn filled(val: T): Self {
            return Self.full(val, val, val, val);
        }

        pub static fn empty(): Self {
            return Self {};
        }

        pub fn isEmpty(): bool {
            return _.main == null && _.intersection == null && _.top == null && _.bottom == null;
        }
    };
}

/// Concrete `VerticalLine(u21)` alias.
pub type VerticalLineChar = VerticalLine(u21);

/// Concrete `VerticalLine(ANSIStr)` alias.
pub type VerticalLineAnsiStr = VerticalLine(ANSIStr);

/// Concrete `VerticalLine(ANSIBuf)` alias.
pub type VerticalLineAnsiBuf = VerticalLine(ANSIBuf);

/// Converts `BordersAnsiStr` into `BordersAnsiBuf` (borrowed view without allocation).
pub fn bordersAnsiStrToBufView(b: BordersAnsiStr): BordersAnsiBuf {
    return BordersAnsiBuf {
        top: if (v := b.top) v.toBufView() else null,
        top_left: if (v := b.top_left) v.toBufView() else null,
        top_right: if (v := b.top_right) v.toBufView() else null,
        top_intersection: if (v := b.top_intersection) v.toBufView() else null,
        bottom: if (v := b.bottom) v.toBufView() else null,
        bottom_left: if (v := b.bottom_left) v.toBufView() else null,
        bottom_right: if (v := b.bottom_right) v.toBufView() else null,
        bottom_intersection: if (v := b.bottom_intersection) v.toBufView() else null,
        horizontal: if (v := b.horizontal) v.toBufView() else null,
        vertical: if (v := b.vertical) v.toBufView() else null,
        intersection: if (v := b.intersection) v.toBufView() else null,
        left: if (v := b.left) v.toBufView() else null,
        left_intersection: if (v := b.left_intersection) v.toBufView() else null,
        right: if (v := b.right) v.toBufView() else null,
        right_intersection: if (v := b.right_intersection) v.toBufView() else null,
    };
}

/// Converts `SidesAnsiStr` into `SidesOptAnsiBuf` (borrowed view).
pub fn sidesAnsiStrToOptBufView(s: SidesAnsiStr): SidesOptAnsiBuf {
    return SidesOptAnsiBuf {
        left: if (!s.left.isEmpty()) s.left.toBufView() else null,
        right: if (!s.right.isEmpty()) s.right.toBufView() else null,
        top: if (!s.top.isEmpty()) s.top.toBufView() else null,
        bottom: if (!s.bottom.isEmpty()) s.bottom.toBufView() else null,
    };
}
