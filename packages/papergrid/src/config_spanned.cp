// Spanned grid configuration (`EntityMap`, `BordersConfig`, `MarginIndent`, `SpannedConfig`).
// Ported from `papergrid/src/config/spanned/{entity_map.rs, borders_config.rs, mod.rs}`.

const std = @import("std");
import { ManagedAutoMap, ManagedVec } from "cap:col";

import { ANSIBuf, ANSIStr } from "./ansi.cp";
import { CompactConfig } from "./config_compact.cp";
import {
    AlignmentHorizontal,
    AlignmentVertical,
    Border,
    BorderAnsiBuf,
    BorderChar,
    Borders,
    BordersAnsiBuf,
    BordersChar,
    Entity,
    Formatting,
    HorizontalLine,
    HorizontalLineAnsiBuf,
    HorizontalLineChar,
    Indent,
    Offset,
    Position,
    SidesIndent,
    SidesOffset,
    SidesOptAnsiBuf,
    VerticalLine,
    VerticalLineAnsiBuf,
    VerticalLineChar,
    bordersAnsiStrToBufView,
    sidesAnsiStrToOptBufView,
} from "./config_types.cp";

/// Generic entity-keyed map storing values for `Global`, `Column`, `Row`, and `Cell` entities.
/// Precedence on lookup: `Cell` > `Column` > `Row` > `Global`.
/// Mirrors `papergrid::config::spanned::EntityMap<T>`.
pub fn EntityMap(comptime T: type): type {
    return struct {
        pub global: T,
        pub columns: ManagedAutoMap<usize, T> = ManagedAutoMap<usize, T>.init(std.heap.page_allocator),
        pub rows: ManagedAutoMap<usize, T> = ManagedAutoMap<usize, T>.init(std.heap.page_allocator),
        pub cells: ManagedAutoMap<Position, T> = ManagedAutoMap<Position, T>.init(std.heap.page_allocator),

        const Self = @This();

        /// Creates a new `EntityMap` with `global` as its default value.
        pub static fn init(global: T): Self {
            return Self {
                global: global,
            };
        }

        /// Releases internal map memory.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            * = alloc;
            _.columns.deinit();
            _.rows.deinit();
            _.cells.deinit();
        }

        /// Returns `true` if no column, row, or cell overrides have been inserted.
        pub fn isEmpty(): bool {
            return _.columns.count() == 0 && _.rows.count() == 0 && _.cells.count() == 0;
        }

        /// Returns the value for `pos` using `Cell > Column > Row > Global` precedence.
        pub fn get(pos: Position): T {
            if (v := _.cells.get(pos)) {
                return v;
            }
            if (v := _.columns.get(pos.col)) {
                return v;
            }
            if (v := _.rows.get(pos.row)) {
                return v;
            }
            return _.global;
        }

        /// Returns a pointer to the global value.
        pub fn asRef(): *const T {
            return &_.global;
        }

        /// Inserts `value` for `entity`.
        /// When inserting a `Column`, populates intersections with existing `Row` overrides.
        /// When inserting a `Row`, populates intersections with existing `Column` overrides.
        pub fn insert(*_, alloc: std.mem.Allocator, entity: Entity, value: T): !void {
            switch (entity) {
                .Column => |col| {
                    if (_.cells.capacity() == 0) _.cells.alloc = alloc;
                    let ri: usize = 0;
                    while (ri < _.rows.slotCount()) {
                        defer ri += 1;
                        if (_.rows.isOccupied(ri)) {
                            try _.cells.put(Position.init(_.rows.keyAt(ri), col), value);
                        }
                    }
                    if (_.columns.capacity() == 0) _.columns.alloc = alloc;
                    try _.columns.put(col, value);
                },
                .Row => |row| {
                    if (_.cells.capacity() == 0) _.cells.alloc = alloc;
                    let ci: usize = 0;
                    while (ci < _.columns.slotCount()) {
                        defer ci += 1;
                        if (_.columns.isOccupied(ci)) {
                            try _.cells.put(Position.init(row, _.columns.keyAt(ci)), value);
                        }
                    }
                    if (_.rows.capacity() == 0) _.rows.alloc = alloc;
                    try _.rows.put(row, value);
                },
                .Cell => |pos| {
                    if (_.cells.capacity() == 0) _.cells.alloc = alloc;
                    try _.cells.put(pos, value);
                },
                .Global => {
                    _.remove(alloc, Entity.global());
                    _.global = value;
                },
            }
        }

        /// Removes overrides matching `entity`.
        pub fn remove(*_, alloc: std.mem.Allocator, entity: Entity) {
            switch (entity) {
                .Global => {
                    _.cells.clearRetainingCapacity();
                    _.rows.clearRetainingCapacity();
                    _.columns.clearRetainingCapacity();
                },
                .Column => |col| {
                    let to_rm = ManagedVec<Position>.init(alloc);
                    defer to_rm.deinit();
                    let ci: usize = 0;
                    while (ci < _.cells.slotCount()) {
                        defer ci += 1;
                        if (_.cells.isOccupied(ci)) {
                            const k = _.cells.keyAt(ci);
                            if (k.col == col) {
                                to_rm.push(k) catch {};
                            }
                        }
                    }
                    for (p of to_rm.items) {
                        * = _.cells.remove(p);
                    }
                },
                .Row => |row| {
                    let to_rm = ManagedVec<Position>.init(alloc);
                    defer to_rm.deinit();
                    let ci: usize = 0;
                    while (ci < _.cells.slotCount()) {
                        defer ci += 1;
                        if (_.cells.isOccupied(ci)) {
                            const k = _.cells.keyAt(ci);
                            if (k.row == row) {
                                to_rm.push(k) catch {};
                            }
                        }
                    }
                    for (p of to_rm.items) {
                        * = _.cells.remove(p);
                    }
                },
                .Cell => |pos| {
                    * = _.cells.remove(pos);
                },
            }
        }

        /// Clones this `EntityMap` into a newly allocated copy.
        pub fn clone(alloc: std.mem.Allocator): !Self {
            let res = Self.init(_.global);
            res.columns = ManagedAutoMap<usize, T>.init(alloc);
            res.rows = ManagedAutoMap<usize, T>.init(alloc);
            res.cells = ManagedAutoMap<Position, T>.init(alloc);
            errdefer res.deinit(alloc);
            let ci: usize = 0;
            while (ci < _.columns.slotCount()) {
                defer ci += 1;
                if (_.columns.isOccupied(ci)) {
                    try res.columns.put(_.columns.keyAt(ci), _.columns.valueAt(ci));
                }
            }
            let ri: usize = 0;
            while (ri < _.rows.slotCount()) {
                defer ri += 1;
                if (_.rows.isOccupied(ri)) {
                    try res.rows.put(_.rows.keyAt(ri), _.rows.valueAt(ri));
                }
            }
            let cell_i: usize = 0;
            while (cell_i < _.cells.slotCount()) {
                defer cell_i += 1;
                if (_.cells.isOccupied(cell_i)) {
                    try res.cells.put(_.cells.keyAt(cell_i), _.cells.valueAt(cell_i));
                }
            }
            return res;
        }
    };
}

/// Grid dimensions pair `(count_rows, count_cols)` used by border queries.
pub struct GridShape {
    pub count_rows: usize = 0,
    pub count_cols: usize = 0,

    pub static fn init(count_rows: usize, count_cols: usize): GridShape {
        return GridShape {
            count_rows: count_rows,
            count_cols: count_cols,
        };
    }
}

/// Tracks which border rows/columns are active on the grid.
/// Mirrors `papergrid::config::spanned::borders_config::BordersLayout`.
pub struct BordersLayout {
    pub left: bool = false,
    pub right: bool = false,
    pub top: bool = false,
    pub bottom: bool = false,
    pub horizontals: ManagedAutoMap<usize, u8> = ManagedAutoMap<usize, u8>.init(std.heap.page_allocator),
    pub verticals: ManagedAutoMap<usize, u8> = ManagedAutoMap<usize, u8>.init(std.heap.page_allocator),

    pub static fn init(): BordersLayout {
        return BordersLayout {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.horizontals.deinit();
        _.verticals.deinit();
    }

    pub fn clear(*_) {
        _.left = false;
        _.right = false;
        _.top = false;
        _.bottom = false;
        _.horizontals.clearRetainingCapacity();
        _.verticals.clearRetainingCapacity();
    }
}

/// Sparse per-cell border map for vertical, horizontal, and intersection overrides.
/// Mirrors `papergrid::config::spanned::borders_config::BordersMap<T>`.
pub fn BordersMap(comptime T: type): type {
    return struct {
        pub vertical: ManagedAutoMap<Position, T> = ManagedAutoMap<Position, T>.init(std.heap.page_allocator),
        pub horizontal: ManagedAutoMap<Position, T> = ManagedAutoMap<Position, T>.init(std.heap.page_allocator),
        pub intersection: ManagedAutoMap<Position, T> = ManagedAutoMap<Position, T>.init(std.heap.page_allocator),

        const Self = @This();

        pub static fn init(): Self {
            return Self {};
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            * = alloc;
            _.vertical.deinit();
            _.horizontal.deinit();
            _.intersection.deinit();
        }

        pub fn clear(*_) {
            _.vertical.clearRetainingCapacity();
            _.horizontal.clearRetainingCapacity();
            _.intersection.clearRetainingCapacity();
        }

        pub fn isEmpty(): bool {
            return _.vertical.count() == 0 && _.horizontal.count() == 0 && _.intersection.count() == 0;
        }
    };
}

/// Complete layered border configuration supporting global default, frame `Borders<T>`,
/// custom `HorizontalLine<T>` / `VerticalLine<T>`, and per-cell `Border<T>` overrides.
/// Mirrors `papergrid::config::spanned::borders_config::BordersConfig<T>`.
pub fn BordersConfig(comptime T: type): type {
    return struct {
        pub global: T? = null,
        pub borders: Borders(T) = Borders(T).empty(),
        pub cells: BordersMap(T) = BordersMap(T).init(),
        pub horizontals: ManagedAutoMap<usize, HorizontalLine(T)> = ManagedAutoMap<usize, HorizontalLine(T)>.init(std.heap.page_allocator),
        pub verticals: ManagedAutoMap<usize, VerticalLine(T)> = ManagedAutoMap<usize, VerticalLine(T)>.init(std.heap.page_allocator),
        pub layout: BordersLayout = BordersLayout.init(),

        const Self = @This();

        pub static fn init(): Self {
            return Self {};
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.cells.deinit(alloc);
            _.horizontals.deinit();
            _.verticals.deinit();
            _.layout.deinit(alloc);
        }

        pub fn clear(*_) {
            _.global = null;
            _.borders = Borders(T).empty();
            _.cells.clear();
            _.horizontals.clearRetainingCapacity();
            _.verticals.clearRetainingCapacity();
            _.layout.clear();
        }

        pub fn isEmpty(): bool {
            return _.global == null &&
                _.borders.isEmpty() &&
                _.cells.isEmpty() &&
                _.horizontals.count() == 0 &&
                _.verticals.count() == 0;
        }

        /// Inserts a per-cell `Border(T)` at `pos`.
        pub fn insertBorder(*_, alloc: std.mem.Allocator, pos: Position, border: Border(T)): !void {
            if (_.cells.horizontal.capacity() == 0) _.cells.horizontal.alloc = alloc;
            if (_.cells.vertical.capacity() == 0) _.cells.vertical.alloc = alloc;
            if (_.cells.intersection.capacity() == 0) _.cells.intersection.alloc = alloc;
            if (_.layout.horizontals.capacity() == 0) _.layout.horizontals.alloc = alloc;
            if (_.layout.verticals.capacity() == 0) _.layout.verticals.alloc = alloc;

            if (c := border.top) {
                try _.cells.horizontal.put(pos, c);
                try _.layout.horizontals.put(pos.row, 1);
            }
            if (c := border.bottom) {
                try _.cells.horizontal.put(pos.add(1, 0), c);
                try _.layout.horizontals.put(pos.row + 1, 1);
            }
            if (c := border.left) {
                try _.cells.vertical.put(pos, c);
                try _.layout.verticals.put(pos.col, 1);
            }
            if (c := border.right) {
                try _.cells.vertical.put(pos.add(0, 1), c);
                try _.layout.verticals.put(pos.col + 1, 1);
            }
            if (c := border.left_top_corner) {
                try _.cells.intersection.put(pos, c);
                try _.layout.horizontals.put(pos.row, 1);
                try _.layout.verticals.put(pos.col, 1);
            }
            if (c := border.right_top_corner) {
                try _.cells.intersection.put(pos.add(0, 1), c);
                try _.layout.horizontals.put(pos.row, 1);
                try _.layout.verticals.put(pos.col + 1, 1);
            }
            if (c := border.left_bottom_corner) {
                try _.cells.intersection.put(pos.add(1, 0), c);
                try _.layout.horizontals.put(pos.row + 1, 1);
                try _.layout.verticals.put(pos.col, 1);
            }
            if (c := border.right_bottom_corner) {
                try _.cells.intersection.put(pos.add(1, 1), c);
                try _.layout.horizontals.put(pos.row + 1, 1);
                try _.layout.verticals.put(pos.col + 1, 1);
            }
        }

        /// Removes per-cell border overrides at `pos` and cleans up layout flags.
        pub fn removeBorder(*_, pos: Position, shape: GridShape) {
            * = _.cells.horizontal.remove(pos);
            * = _.cells.horizontal.remove(pos.add(1, 0));
            * = _.cells.vertical.remove(pos);
            * = _.cells.vertical.remove(pos.add(0, 1));
            * = _.cells.intersection.remove(pos);
            * = _.cells.intersection.remove(pos.add(1, 0));
            * = _.cells.intersection.remove(pos.add(0, 1));
            * = _.cells.intersection.remove(pos.add(1, 1));

            if (!_.checkIsHorizontalSet(pos.row, shape.count_rows)) {
                * = _.layout.horizontals.remove(pos.row);
            }
            if (!_.checkIsHorizontalSet(pos.row + 1, shape.count_rows)) {
                * = _.layout.horizontals.remove(pos.row + 1);
            }
            if (!_.checkIsVerticalSet(pos.col, shape.count_cols)) {
                * = _.layout.verticals.remove(pos.col);
            }
            if (!_.checkIsVerticalSet(pos.col + 1, shape.count_cols)) {
                * = _.layout.verticals.remove(pos.col + 1);
            }
        }

        /// Returns the resolved `Border(T)` for a cell at `pos`.
        pub fn getBorder(pos: Position, shape: GridShape): Border(T) {
            return Border(T).init(
                _.getHorizontal(pos, shape.count_rows),
                _.getHorizontal(pos.add(1, 0), shape.count_rows),
                _.getVertical(pos, shape.count_cols),
                _.getVertical(pos.add(0, 1), shape.count_cols),
                _.getIntersection(pos, shape),
                _.getIntersection(pos.add(1, 0), shape),
                _.getIntersection(pos.add(0, 1), shape),
                _.getIntersection(pos.add(1, 1), shape),
            );
        }

        /// Inserts a custom horizontal line at `row`.
        pub fn insertHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, line: HorizontalLine(T)): !void {
            if (line.left != null) {
                _.layout.left = true;
            }
            if (line.right != null) {
                _.layout.right = true;
            }
            if (_.horizontals.capacity() == 0) _.horizontals.alloc = alloc;
            if (_.layout.horizontals.capacity() == 0) _.layout.horizontals.alloc = alloc;
            try _.horizontals.put(row, line);
            try _.layout.horizontals.put(row, 1);
        }

        pub fn getHorizontalLine(row: usize): HorizontalLine(T)? {
            return _.horizontals.get(row);
        }

        pub fn removeHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, count_rows: usize) {
            * = _.horizontals.remove(row);
            * = _.layout.horizontals.remove(row);
            if (_.hasHorizontal(row, count_rows)) {
                if (_.layout.horizontals.capacity() == 0) _.layout.horizontals.alloc = alloc;
                _.layout.horizontals.put(row, 1) catch {};
            }
        }

        /// Inserts a custom vertical line at `column`.
        pub fn insertVerticalLine(*_, alloc: std.mem.Allocator, column: usize, line: VerticalLine(T)): !void {
            if (line.top != null) {
                _.layout.top = true;
            }
            if (line.bottom != null) {
                _.layout.bottom = true;
            }
            if (_.verticals.capacity() == 0) _.verticals.alloc = alloc;
            if (_.layout.verticals.capacity() == 0) _.layout.verticals.alloc = alloc;
            try _.verticals.put(column, line);
            try _.layout.verticals.put(column, 1);
        }

        pub fn getVerticalLine(column: usize): VerticalLine(T)? {
            return _.verticals.get(column);
        }

        pub fn removeVerticalLine(*_, alloc: std.mem.Allocator, col: usize, count_columns: usize) {
            * = _.verticals.remove(col);
            * = _.layout.verticals.remove(col);
            if (_.hasVertical(col, count_columns)) {
                if (_.layout.verticals.capacity() == 0) _.layout.verticals.alloc = alloc;
                _.layout.verticals.put(col, 1) catch {};
            }
        }

        pub fn setBorders(*_, borders: Borders(T)) {
            _.borders = borders;
        }

        pub fn getBorders(): Borders(T) {
            return _.borders;
        }

        pub fn getGlobal(): T? {
            return _.global;
        }

        pub fn setGlobal(*_, value: T) {
            _.global = value;
        }

        /// Resolves the vertical border value at `pos` for a table with `count_cols` columns.
        pub fn getVertical(pos: Position, count_cols: usize): T? {
            if (v := _.cells.vertical.get(pos)) {
                return v;
            }
            if (vl := _.verticals.get(pos.col)) {
                if (m := vl.main) {
                    return m;
                }
            }
            const frame_v: T? = if (pos.col == count_cols)
                _.borders.right
            else if (pos.col == 0)
                _.borders.left
            else
                _.borders.vertical;

            if (fv := frame_v) {
                return fv;
            }
            return _.global;
        }

        /// Resolves the horizontal border value at `pos` for a table with `count_rows` rows.
        pub fn getHorizontal(pos: Position, count_rows: usize): T? {
            if (h := _.cells.horizontal.get(pos)) {
                return h;
            }
            if (hl := _.horizontals.get(pos.row)) {
                if (m := hl.main) {
                    return m;
                }
            }
            const frame_h: T? = if (pos.row == 0)
                _.borders.top
            else if (pos.row == count_rows)
                _.borders.bottom
            else
                _.borders.horizontal;

            if (fh := frame_h) {
                return fh;
            }
            return _.global;
        }

        /// Resolves the intersection border value at `pos` for a table with `shape`.
        pub fn getIntersection(pos: Position, shape: GridShape): T? {
            const use_top = pos.row == 0;
            const use_bottom = pos.row == shape.count_rows;
            const use_left = pos.col == 0;
            const use_right = pos.col == shape.count_cols;

            if (ic := _.cells.intersection.get(pos)) {
                return ic;
            }

            if (hl := _.horizontals.get(pos.row)) {
                if (use_left && hl.left != null) {
                    return hl.left;
                } else if (use_right && hl.right != null) {
                    return hl.right;
                } else if (!use_right && !use_left && hl.intersection != null) {
                    return hl.intersection;
                }
            }

            if (vl := _.verticals.get(pos.col)) {
                if (use_top && vl.top != null) {
                    return vl.top;
                } else if (use_bottom && vl.bottom != null) {
                    return vl.bottom;
                } else if (!use_top && !use_bottom && vl.intersection != null) {
                    return vl.intersection;
                }
            }

            const frame_i: T? = if (use_top && use_left)
                _.borders.top_left
            else if (use_top && use_right)
                _.borders.top_right
            else if (use_bottom && use_left)
                _.borders.bottom_left
            else if (use_bottom && use_right)
                _.borders.bottom_right
            else if (use_top)
                _.borders.top_intersection
            else if (use_bottom)
                _.borders.bottom_intersection
            else if (use_left)
                _.borders.left_intersection
            else if (use_right)
                _.borders.right_intersection
            else
                _.borders.intersection;

            if (fi := frame_i) {
                return fi;
            }

            return _.global;
        }

        pub fn hasHorizontal(row: usize, count_rows: usize): bool {
            return _.global != null ||
                (row == 0 && _.borders.hasTop()) ||
                (row == count_rows && _.borders.hasBottom()) ||
                (row > 0 && row < count_rows && _.borders.hasHorizontal()) ||
                _.isHorizontalSet(row, count_rows);
        }

        pub fn hasVertical(col: usize, count_cols: usize): bool {
            return _.global != null ||
                (col == 0 && _.borders.hasLeft()) ||
                (col == count_cols && _.borders.hasRight()) ||
                (col > 0 && col < count_cols && _.borders.hasVertical()) ||
                _.isVerticalSet(col, count_cols);
        }

        pub fn isHorizontalSet(row: usize, count_rows: usize): bool {
            return (row == 0 && _.layout.top) ||
                (row == count_rows && _.layout.bottom) ||
                _.layout.horizontals.contains(row);
        }

        pub fn isVerticalSet(col: usize, count_cols: usize): bool {
            return (col == 0 && _.layout.left) ||
                (col == count_cols && _.layout.right) ||
                _.layout.verticals.contains(col);
        }

        fn checkIsHorizontalSet(row: usize, count_rows: usize): bool {
            if ((row == 0 && _.layout.top) || (row == count_rows && _.layout.bottom)) {
                return true;
            }
            let hi: usize = 0;
            while (hi < _.cells.horizontal.slotCount()) {
                defer hi += 1;
                if (_.cells.horizontal.isOccupied(hi) && _.cells.horizontal.keyAt(hi).row == row) return true;
            }
            let ii: usize = 0;
            while (ii < _.cells.intersection.slotCount()) {
                defer ii += 1;
                if (_.cells.intersection.isOccupied(ii) && _.cells.intersection.keyAt(ii).row == row) return true;
            }
            return false;
        }

        fn checkIsVerticalSet(col: usize, count_cols: usize): bool {
            if ((col == 0 && _.layout.left) || (col == count_cols && _.layout.right)) {
                return true;
            }
            let vi: usize = 0;
            while (vi < _.cells.vertical.slotCount()) {
                defer vi += 1;
                if (_.cells.vertical.isOccupied(vi) && _.cells.vertical.keyAt(vi).col == col) return true;
            }
            let ii: usize = 0;
            while (ii < _.cells.intersection.slotCount()) {
                defer ii += 1;
                if (_.cells.intersection.isOccupied(ii) && _.cells.intersection.keyAt(ii).col == col) return true;
            }
            return false;
        }
    };
}

/// Key combining `(Position, Offset)` for horizontal/vertical border char & color overrides.
pub struct PosOffsetKey {
    pub pos: Position,
    pub is_end: usize,
    pub offset: usize,

    pub static fn init(pos: Position, off: Offset): PosOffsetKey {
        return switch (off) {
            .Start => |n| PosOffsetKey { pos: pos, is_end: 0, offset: n },
            .End => |n| PosOffsetKey { pos: pos, is_end: 1, offset: n },
        };
    }
}

/// A margin side with indent, offset, and optional ANSI color.
pub struct MarginIndent {
    pub indent: Indent = Indent.zero(),
    pub offset: Offset = Offset.default(),
    pub color: ANSIBuf? = null,

    pub static fn default(): MarginIndent {
        return MarginIndent {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.color != null) {
            _.color.?.deinit(alloc);
            _.color = null;
        }
    }
}

/// All four margin sides for `SpannedConfig`.
pub struct MarginSides {
    pub top: MarginIndent = MarginIndent.default(),
    pub bottom: MarginIndent = MarginIndent.default(),
    pub left: MarginIndent = MarginIndent.default(),
    pub right: MarginIndent = MarginIndent.default(),

    pub static fn default(): MarginSides {
        return MarginSides {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.top.deinit(alloc);
        _.bottom.deinit(alloc);
        _.left.deinit(alloc);
        _.right.deinit(alloc);
    }
}

/// Full-featured grid configuration supporting spans, borders, border colors,
/// per-offset horizontal/vertical char & color overrides, padding, margins,
/// alignments, formatting flags, and justification.
///
/// Mirrors `papergrid::config::spanned::SpannedConfig`.
pub struct SpannedConfig {
    pub margin: MarginSides = MarginSides.default(),
    pub padding: EntityMap(SidesIndent) = EntityMap(SidesIndent).init(SidesIndent.zero()),
    pub padding_color: EntityMap(SidesOptAnsiBuf) = EntityMap(SidesOptAnsiBuf).init(SidesOptAnsiBuf.empty()),
    pub alignment_h: EntityMap(AlignmentHorizontal) = EntityMap(AlignmentHorizontal).init(AlignmentHorizontal.Left),
    pub alignment_v: EntityMap(AlignmentVertical) = EntityMap(AlignmentVertical).init(AlignmentVertical.Top),
    pub formatting_trim_h: EntityMap(bool) = EntityMap(bool).init(false),
    pub formatting_trim_v: EntityMap(bool) = EntityMap(bool).init(false),
    pub formatting_line_alignment: EntityMap(bool) = EntityMap(bool).init(false),
    pub span_columns: ManagedAutoMap<Position, usize> = ManagedAutoMap<Position, usize>.init(std.heap.page_allocator),
    pub span_rows: ManagedAutoMap<Position, usize> = ManagedAutoMap<Position, usize>.init(std.heap.page_allocator),
    pub borders: BordersConfig(u21) = BordersConfig(u21).init(),
    pub borders_colors: BordersConfig(ANSIBuf) = BordersConfig(ANSIBuf).init(),
    pub borders_missing_char: u21 = ' ',
    pub horizontal_chars: ManagedAutoMap<PosOffsetKey, u21> = ManagedAutoMap<PosOffsetKey, u21>.init(std.heap.page_allocator),
    pub horizontal_chars_pos: ManagedAutoMap<Position, u8> = ManagedAutoMap<Position, u8>.init(std.heap.page_allocator),
    pub horizontal_colors: ManagedAutoMap<PosOffsetKey, ANSIBuf> = ManagedAutoMap<PosOffsetKey, ANSIBuf>.init(std.heap.page_allocator),
    pub vertical_chars: ManagedAutoMap<PosOffsetKey, u21> = ManagedAutoMap<PosOffsetKey, u21>.init(std.heap.page_allocator),
    pub vertical_chars_pos: ManagedAutoMap<Position, u8> = ManagedAutoMap<Position, u8>.init(std.heap.page_allocator),
    pub vertical_colors: ManagedAutoMap<PosOffsetKey, ANSIBuf> = ManagedAutoMap<PosOffsetKey, ANSIBuf>.init(std.heap.page_allocator),
    pub justification: EntityMap(u21) = EntityMap(u21).init(' '),
    pub justification_color: EntityMap(ANSIBuf?) = EntityMap(ANSIBuf?).init(null),

    /// Creates a new default `SpannedConfig`.
    pub static fn init(): SpannedConfig {
        return SpannedConfig {};
    }

    /// Alias for `init()`.
    pub static fn default(): SpannedConfig {
        return SpannedConfig {};
    }

    /// Converts a `CompactConfig` into a `SpannedConfig`.
    pub static fn fromCompactConfig(alloc: std.mem.Allocator, compact: CompactConfig): !SpannedConfig {
        let cfg = SpannedConfig.init();
        errdefer cfg.deinit(alloc);

        try cfg.setPadding(alloc, Entity.global(), compact.getPadding());
        try cfg.setPaddingColor(alloc, Entity.global(), sidesAnsiStrToOptBufView(compact.getPaddingColor()));
        cfg.setMargin(compact.getMargin());
        cfg.setMarginColor(sidesAnsiStrToOptBufView(compact.getMarginColor()));
        try cfg.setAlignmentHorizontal(alloc, Entity.global(), compact.getAlignmentHorizontal());
        cfg.setBorders(compact.getBorders());
        cfg.setBordersColor(bordersAnsiStrToBufView(compact.getBordersColor()));

        return cfg;
    }

    /// Releases all internal hash maps.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.margin.deinit(alloc);
        _.padding.deinit(alloc);
        _.padding_color.deinit(alloc);
        _.alignment_h.deinit(alloc);
        _.alignment_v.deinit(alloc);
        _.formatting_trim_h.deinit(alloc);
        _.formatting_trim_v.deinit(alloc);
        _.formatting_line_alignment.deinit(alloc);
        _.span_columns.deinit();
        _.span_rows.deinit();
        _.borders.deinit(alloc);
        _.borders_colors.deinit(alloc);
        _.horizontal_chars.deinit();
        _.horizontal_chars_pos.deinit();
        _.horizontal_colors.deinit();
        _.vertical_chars.deinit();
        _.vertical_chars_pos.deinit();
        _.vertical_colors.deinit();
        _.justification.deinit(alloc);
        _.justification_color.deinit(alloc);
    }

    // ---- Margin ----

    pub fn setMargin(*_, margin: SidesIndent) {
        _.margin.left.indent = margin.left;
        _.margin.right.indent = margin.right;
        _.margin.top.indent = margin.top;
        _.margin.bottom.indent = margin.bottom;
    }

    pub fn setMarginColor(*_, margin: SidesOptAnsiBuf) {
        _.margin.left.color = margin.left;
        _.margin.right.color = margin.right;
        _.margin.top.color = margin.top;
        _.margin.bottom.color = margin.bottom;
    }

    pub fn setMarginOffset(*_, margin: SidesOffset) {
        _.margin.left.offset = margin.left;
        _.margin.right.offset = margin.right;
        _.margin.top.offset = margin.top;
        _.margin.bottom.offset = margin.bottom;
    }

    pub fn getMargin(): SidesIndent {
        return SidesIndent.init(
            _.margin.left.indent,
            _.margin.right.indent,
            _.margin.top.indent,
            _.margin.bottom.indent,
        );
    }

    pub fn getMarginColor(): SidesOptAnsiBuf {
        return SidesOptAnsiBuf.init(
            _.margin.left.color,
            _.margin.right.color,
            _.margin.top.color,
            _.margin.bottom.color,
        );
    }

    pub fn getMarginOffset(): SidesOffset {
        return SidesOffset.init(
            _.margin.left.offset,
            _.margin.right.offset,
            _.margin.top.offset,
            _.margin.bottom.offset,
        );
    }

    pub fn hasMargin(): bool {
        const m = _.getMargin();
        return m.top.size > 0 || m.bottom.size > 0 || m.left.size > 0 || m.right.size > 0;
    }

    // ---- Borders & Lines ----

    pub fn removeBorders(*_) {
        _.borders.clear();
    }

    pub fn removeBordersColors(*_) {
        _.borders_colors.clear();
    }

    pub fn removeColorLineHorizontal(*_) {
        _.horizontal_colors.clearRetainingCapacity();
    }

    pub fn removeColorLineVertical(*_) {
        _.vertical_colors.clearRetainingCapacity();
    }

    pub fn removeHorizontalChars(*_) {
        _.horizontal_chars.clearRetainingCapacity();
        _.horizontal_chars_pos.clearRetainingCapacity();
    }

    pub fn removeVerticalChars(*_) {
        _.vertical_chars.clearRetainingCapacity();
        _.vertical_chars_pos.clearRetainingCapacity();
    }

    pub fn setBorders(*_, borders: BordersChar) {
        _.borders.setBorders(borders);
    }

    pub fn getBorderDefault(): u21? {
        return _.borders.getGlobal();
    }

    pub fn setBorderDefault(*_, c: u21) {
        _.borders.setGlobal(c);
    }

    pub fn getBorders(): BordersChar {
        return _.borders.getBorders();
    }

    pub fn insertHorizontalLine(*_, alloc: std.mem.Allocator, line: usize, val: HorizontalLineChar): !void {
        try _.borders.insertHorizontalLine(alloc, line, val);
    }

    pub fn removeHorizontalLine(*_, alloc: std.mem.Allocator, line: usize, count_rows: usize) {
        _.borders.removeHorizontalLine(alloc, line, count_rows);
    }

    pub fn getHorizontalLine(line: usize): HorizontalLineChar? {
        return _.borders.getHorizontalLine(line);
    }

    pub fn insertVerticalLine(*_, alloc: std.mem.Allocator, line: usize, val: VerticalLineChar): !void {
        try _.borders.insertVerticalLine(alloc, line, val);
    }

    pub fn removeVerticalLine(*_, alloc: std.mem.Allocator, line: usize, count_columns: usize) {
        _.borders.removeVerticalLine(alloc, line, count_columns);
    }

    pub fn getVerticalLine(line: usize): VerticalLineChar? {
        return _.borders.getVerticalLine(line);
    }

    // ---- Horizontal / Vertical Offset Char & Color Overrides ----

    pub fn setHorizontalChar(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void {
        if (_.horizontal_chars.capacity() == 0) _.horizontal_chars.alloc = alloc;
        if (_.horizontal_chars_pos.capacity() == 0) _.horizontal_chars_pos.alloc = alloc;
        try _.horizontal_chars.put(PosOffsetKey.init(pos, offset), c);
        try _.horizontal_chars_pos.put(pos, 1);
    }

    pub fn lookupHorizontalChar(pos: Position, offset: usize, end: usize): u21? {
        if (c := _.horizontal_chars.get(PosOffsetKey.init(pos, Offset.start(offset)))) {
            return c;
        }
        if (end > offset) {
            const end_off = if (end == 0) 0 else end - offset - 1;
            return _.horizontal_chars.get(PosOffsetKey.init(pos, Offset.end(end_off)));
        }
        return null;
    }

    pub fn isOverriddenHorizontal(pos: Position): bool {
        return _.horizontal_chars_pos.contains(pos);
    }

    pub fn removeOverriddenHorizontal(*_, alloc: std.mem.Allocator, pos: Position) {
        * = _.horizontal_chars_pos.remove(pos);
        let to_rm = ManagedVec<PosOffsetKey>.init(alloc);
        let hi: usize = 0;
        while (hi < _.horizontal_chars.slotCount()) {
            defer hi += 1;
            if (_.horizontal_chars.isOccupied(hi)) {
                const k = _.horizontal_chars.keyAt(hi);
                if (k.pos.eql(pos)) {
                    to_rm.push(k) catch {};
                }
            }
        }
        for (k of to_rm.items) {
            * = _.horizontal_chars.remove(k);
        }
    }

    pub fn setVerticalChar(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void {
        if (_.vertical_chars.capacity() == 0) _.vertical_chars.alloc = alloc;
        if (_.vertical_chars_pos.capacity() == 0) _.vertical_chars_pos.alloc = alloc;
        try _.vertical_chars.put(PosOffsetKey.init(pos, offset), c);
        try _.vertical_chars_pos.put(pos, 1);
    }

    pub fn lookupVerticalChar(pos: Position, offset: usize, end: usize): u21? {
        if (c := _.vertical_chars.get(PosOffsetKey.init(pos, Offset.start(offset)))) {
            return c;
        }
        if (end > offset) {
            const end_off = if (end == 0) 0 else end - offset - 1;
            return _.vertical_chars.get(PosOffsetKey.init(pos, Offset.end(end_off)));
        }
        return null;
    }

    pub fn isOverriddenVertical(pos: Position): bool {
        return _.vertical_chars_pos.contains(pos);
    }

    pub fn removeOverriddenVertical(*_, alloc: std.mem.Allocator, pos: Position) {
        * = _.vertical_chars_pos.remove(pos);
        let to_rm = ManagedVec<PosOffsetKey>.init(alloc);
        let vi: usize = 0;
        while (vi < _.vertical_chars.slotCount()) {
            defer vi += 1;
            if (_.vertical_chars.isOccupied(vi)) {
                const k = _.vertical_chars.keyAt(vi);
                if (k.pos.eql(pos)) {
                    to_rm.push(k) catch {};
                }
            }
        }
        for (k of to_rm.items) {
            * = _.vertical_chars.remove(k);
        }
    }

    pub fn setHorizontalCharColor(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void {
        if (_.horizontal_colors.capacity() == 0) _.horizontal_colors.alloc = alloc;
        try _.horizontal_colors.put(PosOffsetKey.init(pos, offset), c);
    }

    pub fn lookupHorizontalColor(pos: Position, offset: usize, end: usize): ANSIBuf? {
        if (c := _.horizontal_colors.get(PosOffsetKey.init(pos, Offset.start(offset)))) {
            return c;
        }
        if (end > offset) {
            const end_off = if (end == 0) 0 else end - offset - 1;
            return _.horizontal_colors.get(PosOffsetKey.init(pos, Offset.end(end_off)));
        }
        return null;
    }

    pub fn setVerticalCharColor(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void {
        if (_.vertical_colors.capacity() == 0) _.vertical_colors.alloc = alloc;
        try _.vertical_colors.put(PosOffsetKey.init(pos, offset), c);
    }

    pub fn lookupVerticalColor(pos: Position, offset: usize, end: usize): ANSIBuf? {
        if (c := _.vertical_colors.get(PosOffsetKey.init(pos, Offset.start(offset)))) {
            return c;
        }
        if (end > offset) {
            const end_off = if (end == 0) 0 else end - offset - 1;
            return _.vertical_colors.get(PosOffsetKey.init(pos, Offset.end(end_off)));
        }
        return null;
    }

    // ---- Padding ----

    pub fn setPadding(*_, alloc: std.mem.Allocator, entity: Entity, padding: SidesIndent): !void {
        try _.padding.insert(alloc, entity, padding);
    }

    pub fn setPaddingColor(*_, alloc: std.mem.Allocator, entity: Entity, padding: SidesOptAnsiBuf): !void {
        try _.padding_color.insert(alloc, entity, padding);
    }

    pub fn getPadding(pos: Position): SidesIndent {
        return _.padding.get(pos);
    }

    pub fn getPaddingColor(pos: Position): SidesOptAnsiBuf {
        return _.padding_color.get(pos);
    }

    // ---- Formatting ----

    pub fn setTrimHorizontal(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.formatting_trim_h.insert(alloc, entity, on);
    }

    pub fn getTrimHorizontal(pos: Position): bool {
        return _.formatting_trim_h.get(pos);
    }

    pub fn setTrimVertical(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.formatting_trim_v.insert(alloc, entity, on);
    }

    pub fn getTrimVertical(pos: Position): bool {
        return _.formatting_trim_v.get(pos);
    }

    pub fn setLineAlignment(*_, alloc: std.mem.Allocator, entity: Entity, on: bool): !void {
        try _.formatting_line_alignment.insert(alloc, entity, on);
    }

    pub fn getLineAlignment(pos: Position): bool {
        return _.formatting_line_alignment.get(pos);
    }

    pub fn getFormatting(pos: Position): Formatting {
        return Formatting.init(
            _.formatting_trim_h.get(pos),
            _.formatting_trim_v.get(pos),
            _.formatting_line_alignment.get(pos),
        );
    }

    // ---- Alignment ----

    pub fn setAlignmentVertical(*_, alloc: std.mem.Allocator, entity: Entity, alignment: AlignmentVertical): !void {
        try _.alignment_v.insert(alloc, entity, alignment);
    }

    pub fn getAlignmentVertical(pos: Position): AlignmentVertical {
        return _.alignment_v.get(pos);
    }

    pub fn setAlignmentHorizontal(*_, alloc: std.mem.Allocator, entity: Entity, alignment: AlignmentHorizontal): !void {
        try _.alignment_h.insert(alloc, entity, alignment);
    }

    pub fn getAlignmentHorizontal(pos: Position): AlignmentHorizontal {
        return _.alignment_h.get(pos);
    }

    // ---- Per-cell Borders & Border Colors ----

    pub fn setBorder(*_, alloc: std.mem.Allocator, pos: Position, border: BorderChar): !void {
        try _.borders.insertBorder(alloc, pos, border);
    }

    pub fn getBorder(pos: Position, shape: GridShape): BorderChar {
        return _.borders.getBorder(pos, shape);
    }

    pub fn getBorderColor(pos: Position, shape: GridShape): BorderAnsiBuf {
        return _.borders_colors.getBorder(pos, shape);
    }

    pub fn setBordersMissing(*_, c: u21) {
        _.borders_missing_char = c;
    }

    pub fn getBordersMissing(): u21 {
        return _.borders_missing_char;
    }

    pub fn getBorderColorDefault(): ANSIBuf? {
        return _.borders_colors.getGlobal();
    }

    pub fn setBorderColorDefault(*_, clr: ANSIBuf) {
        _.borders_colors.clear();
        _.borders_colors.setGlobal(clr);
    }

    pub fn getColorBorders(): BordersAnsiBuf {
        return _.borders_colors.getBorders();
    }

    pub fn setBordersColor(*_, clrs: BordersAnsiBuf) {
        _.borders_colors.setBorders(clrs);
    }

    pub fn setBorderColor(*_, alloc: std.mem.Allocator, pos: Position, border: BorderAnsiBuf): !void {
        try _.borders_colors.insertBorder(alloc, pos, border);
    }

    pub fn removeBorder(*_, pos: Position, shape: GridShape) {
        _.borders.removeBorder(pos, shape);
    }

    pub fn removeBorderColor(*_, pos: Position, shape: GridShape) {
        _.borders_colors.removeBorder(pos, shape);
    }

    // ---- Justification ----

    pub fn getJustification(pos: Position): u21 {
        return _.justification.get(pos);
    }

    pub fn getJustificationColor(pos: Position): ANSIBuf? {
        return _.justification_color.get(pos);
    }

    pub fn setJustification(*_, alloc: std.mem.Allocator, entity: Entity, c: u21): !void {
        try _.justification.insert(alloc, entity, c);
    }

    pub fn setJustificationColor(*_, alloc: std.mem.Allocator, entity: Entity, color: ANSIBuf?): !void {
        try _.justification_color.insert(alloc, entity, color);
    }

    // ---- Spans ----

    pub fn getColumnSpan(pos: Position): usize? {
        return _.span_columns.get(pos);
    }

    pub fn getRowSpan(pos: Position): usize? {
        return _.span_rows.get(pos);
    }

    pub fn removeColumnSpans(*_) {
        _.span_columns.clearRetainingCapacity();
    }

    pub fn removeRowSpans(*_) {
        _.span_rows.clearRetainingCapacity();
    }

    pub fn setColumnSpan(*_, alloc: std.mem.Allocator, pos: Position, span: usize): !void {
        if (span == 0) {
            return;
        }
        if (span == 1) {
            * = _.span_columns.remove(pos);
            return;
        }
        if (_.span_columns.capacity() == 0) _.span_columns.alloc = alloc;
        try _.span_columns.put(pos, span);
    }

    pub fn hasColumnSpans(): bool {
        return _.span_columns.count() > 0;
    }

    pub fn setRowSpan(*_, alloc: std.mem.Allocator, pos: Position, span: usize): !void {
        if (span == 0) {
            return;
        }
        if (span == 1) {
            * = _.span_rows.remove(pos);
            return;
        }
        if (_.span_rows.capacity() == 0) _.span_rows.alloc = alloc;
        try _.span_rows.put(pos, span);
    }

    pub fn hasRowSpans(): bool {
        return _.span_rows.count() > 0;
    }

    // ---- Feature Predicates ----

    pub fn hasBorderColors(): bool {
        return !_.borders_colors.isEmpty();
    }

    pub fn hasOffsetChars(): bool {
        return _.horizontal_chars.count() > 0 || _.vertical_chars.count() > 0;
    }

    pub fn hasJustification(): bool {
        return !_.justification.isEmpty() ||
            _.justification.global != ' ' ||
            !_.justification_color.isEmpty() ||
            _.justification_color.global != null;
    }

    pub fn hasPadding(): bool {
        return !_.padding.isEmpty();
    }

    pub fn hasPaddingColor(): bool {
        if (!_.padding_color.global.isEmpty()) {
            return true;
        }
        let ci: usize = 0;
        while (ci < _.padding_color.columns.slotCount()) {
            defer ci += 1;
            if (_.padding_color.columns.isOccupied(ci) && !_.padding_color.columns.valueAt(ci).isEmpty()) return true;
        }
        let ri: usize = 0;
        while (ri < _.padding_color.rows.slotCount()) {
            defer ri += 1;
            if (_.padding_color.rows.isOccupied(ri) && !_.padding_color.rows.valueAt(ri).isEmpty()) return true;
        }
        let cell_i: usize = 0;
        while (cell_i < _.padding_color.cells.slotCount()) {
            defer cell_i += 1;
            if (_.padding_color.cells.isOccupied(cell_i) && !_.padding_color.cells.valueAt(cell_i).isEmpty()) return true;
        }
        return false;
    }

    pub fn hasFormatting(): bool {
        return !_.formatting_trim_h.isEmpty() ||
            !_.formatting_trim_v.isEmpty() ||
            !_.formatting_line_alignment.isEmpty();
    }

    pub fn hasAlignmentVertical(): bool {
        return !_.alignment_v.isEmpty();
    }

    pub fn hasAlignmentHorizontal(): bool {
        return !_.alignment_h.isEmpty();
    }

    // ---- Resolved Border Queries ----

    pub fn getIntersection(pos: Position, shape: GridShape): u21? {
        if (c := _.borders.getIntersection(pos, shape)) {
            return c;
        }
        if (_.hasHorizontal(pos.row, shape.count_rows) && _.hasVertical(pos.col, shape.count_cols)) {
            return _.getBordersMissing();
        }
        return null;
    }

    pub fn getHorizontal(pos: Position, count_rows: usize): u21? {
        if (c := _.borders.getHorizontal(pos, count_rows)) {
            return c;
        }
        if (_.hasHorizontal(pos.row, count_rows)) {
            return _.getBordersMissing();
        }
        return null;
    }

    pub fn getVertical(pos: Position, count_columns: usize): u21? {
        if (c := _.borders.getVertical(pos, count_columns)) {
            return c;
        }
        if (_.hasVertical(pos.col, count_columns)) {
            return _.getBordersMissing();
        }
        return null;
    }

    pub fn getHorizontalColor(pos: Position, count_rows: usize): ANSIBuf? {
        return _.borders_colors.getHorizontal(pos, count_rows);
    }

    pub fn getVerticalColor(pos: Position, count_columns: usize): ANSIBuf? {
        return _.borders_colors.getVertical(pos, count_columns);
    }

    pub fn getIntersectionColor(pos: Position, shape: GridShape): ANSIBuf? {
        return _.borders_colors.getIntersection(pos, shape);
    }

    pub fn hasHorizontal(row: usize, count_rows: usize): bool {
        return _.borders.hasHorizontal(row, count_rows);
    }

    pub fn hasVertical(col: usize, count_columns: usize): bool {
        return _.borders.hasVertical(col, count_columns);
    }

    pub fn countHorizontal(count_rows: usize): usize {
        let count: usize = 0;
        let row: usize = 0;
        while (row < (count_rows + 1)) {
            defer row += 1;
            if (_.hasHorizontal(row, count_rows)) {
                count += 1;
            }
        }
        return count;
    }

    pub fn countVertical(count_columns: usize): usize {
        let count: usize = 0;
        let col: usize = 0;
        while (col < (count_columns + 1)) {
            defer col += 1;
            if (_.hasVertical(col, count_columns)) {
                count += 1;
            }
        }
        return count;
    }

    // ---- Span Visibility Predicates ----

    pub fn isCellVisible(pos: Position): bool {
        return !(_.isCellCoveredByColumnSpan(pos) ||
            _.isCellCoveredByRowSpan(pos) ||
            _.isCellCoveredByBothSpans(pos));
    }

    pub fn isCellCoveredByColumnSpan(pos: Position): bool {
        let i: usize = 0;
        while (i < _.span_columns.slotCount()) {
            defer i += 1;
            if (_.span_columns.isOccupied(i)) {
                const p = _.span_columns.keyAt(i);
                const span = _.span_columns.valueAt(i);
                if (p.row == pos.row && pos.col > p.col && pos.col < p.col + span) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn isCellCoveredByRowSpan(pos: Position): bool {
        let i: usize = 0;
        while (i < _.span_rows.slotCount()) {
            defer i += 1;
            if (_.span_rows.isOccupied(i)) {
                const p = _.span_rows.keyAt(i);
                const span = _.span_rows.valueAt(i);
                if (p.col == pos.col && pos.row > p.row && pos.row < p.row + span) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn isCellCoveredByBothSpans(pos: Position): bool {
        if (!_.hasColumnSpans() || !_.hasRowSpans()) {
            return false;
        }
        let i: usize = 0;
        while (i < _.span_rows.slotCount()) {
            defer i += 1;
            if (_.span_rows.isOccupied(i)) {
                const p1 = _.span_rows.keyAt(i);
                const row_span = _.span_rows.valueAt(i);
                if (pos.row > p1.row && pos.row < p1.row + row_span) {
                    if (col_span := _.span_columns.get(p1)) {
                        if (pos.col > p1.col && pos.col < p1.col + col_span) {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }
}
