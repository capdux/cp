// Spanned grid configuration (`EntityMap`, `BordersConfig`, `MarginIndent`, `SpannedConfig`).
// Ported from `papergrid/src/config/spanned/{entity_map.rs, borders_config.rs, mod.rs}`.

const std = @import("std");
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
        pub columns: std.AutoHashMapUnmanaged(usize, T) = .{},
        pub rows: std.AutoHashMapUnmanaged(usize, T) = .{},
        pub cells: std.AutoHashMapUnmanaged(Position, T) = .{},

        const Self = @This();

        /// Creates a new `EntityMap` with `global` as its default value.
        pub static fn init(global: T): Self {
            return Self {
                global: global,
            };
        }

        /// Releases internal map memory.
        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.columns.deinit(alloc);
            _.rows.deinit(alloc);
            _.cells.deinit(alloc);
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
                    let rit = _.rows.keyIterator();
                    while (row_ptr := rit.next()) {
                        try _.cells.put(alloc, Position.init(row_ptr.*, col), value);
                    }
                    try _.columns.put(alloc, col, value);
                },
                .Row => |row| {
                    let cit = _.columns.keyIterator();
                    while (col_ptr := cit.next()) {
                        try _.cells.put(alloc, Position.init(row, col_ptr.*), value);
                    }
                    try _.rows.put(alloc, row, value);
                },
                .Cell => |pos| {
                    try _.cells.put(alloc, pos, value);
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
                    let to_rm: std.ArrayList(Position) = .empty;
                    defer to_rm.deinit(alloc);
                    let kit = _.cells.keyIterator();
                    while (k := kit.next()) {
                        if (k.col == col) {
                            to_rm.append(alloc, k.*) catch {};
                        }
                    }
                    for (p of to_rm.items) {
                        * = _.cells.remove(p);
                    }
                },
                .Row => |row| {
                    let to_rm: std.ArrayList(Position) = .empty;
                    defer to_rm.deinit(alloc);
                    let kit = _.cells.keyIterator();
                    while (k := kit.next()) {
                        if (k.row == row) {
                            to_rm.append(alloc, k.*) catch {};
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
            errdefer res.deinit(alloc);
            res.columns = try _.columns.clone(alloc);
            res.rows = try _.rows.clone(alloc);
            res.cells = try _.cells.clone(alloc);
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
    pub horizontals: std.AutoHashMapUnmanaged(usize, void) = .{},
    pub verticals: std.AutoHashMapUnmanaged(usize, void) = .{},

    pub static fn init(): BordersLayout {
        return BordersLayout {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.horizontals.deinit(alloc);
        _.verticals.deinit(alloc);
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
        pub vertical: std.AutoHashMapUnmanaged(Position, T) = .{},
        pub horizontal: std.AutoHashMapUnmanaged(Position, T) = .{},
        pub intersection: std.AutoHashMapUnmanaged(Position, T) = .{},

        const Self = @This();

        pub static fn init(): Self {
            return Self {};
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.vertical.deinit(alloc);
            _.horizontal.deinit(alloc);
            _.intersection.deinit(alloc);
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
        pub horizontals: std.AutoHashMapUnmanaged(usize, HorizontalLine(T)) = .{},
        pub verticals: std.AutoHashMapUnmanaged(usize, VerticalLine(T)) = .{},
        pub layout: BordersLayout = BordersLayout.init(),

        const Self = @This();

        pub static fn init(): Self {
            return Self {};
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.cells.deinit(alloc);
            _.horizontals.deinit(alloc);
            _.verticals.deinit(alloc);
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
            if (c := border.top) {
                try _.cells.horizontal.put(alloc, pos, c);
                try _.layout.horizontals.put(alloc, pos.row, std.mem.zeroes(void));
            }
            if (c := border.bottom) {
                try _.cells.horizontal.put(alloc, pos.add(1, 0), c);
                try _.layout.horizontals.put(alloc, pos.row + 1, std.mem.zeroes(void));
            }
            if (c := border.left) {
                try _.cells.vertical.put(alloc, pos, c);
                try _.layout.verticals.put(alloc, pos.col, std.mem.zeroes(void));
            }
            if (c := border.right) {
                try _.cells.vertical.put(alloc, pos.add(0, 1), c);
                try _.layout.verticals.put(alloc, pos.col + 1, std.mem.zeroes(void));
            }
            if (c := border.left_top_corner) {
                try _.cells.intersection.put(alloc, pos, c);
                try _.layout.horizontals.put(alloc, pos.row, std.mem.zeroes(void));
                try _.layout.verticals.put(alloc, pos.col, std.mem.zeroes(void));
            }
            if (c := border.right_top_corner) {
                try _.cells.intersection.put(alloc, pos.add(0, 1), c);
                try _.layout.horizontals.put(alloc, pos.row, std.mem.zeroes(void));
                try _.layout.verticals.put(alloc, pos.col + 1, std.mem.zeroes(void));
            }
            if (c := border.left_bottom_corner) {
                try _.cells.intersection.put(alloc, pos.add(1, 0), c);
                try _.layout.horizontals.put(alloc, pos.row + 1, std.mem.zeroes(void));
                try _.layout.verticals.put(alloc, pos.col, std.mem.zeroes(void));
            }
            if (c := border.right_bottom_corner) {
                try _.cells.intersection.put(alloc, pos.add(1, 1), c);
                try _.layout.horizontals.put(alloc, pos.row + 1, std.mem.zeroes(void));
                try _.layout.verticals.put(alloc, pos.col + 1, std.mem.zeroes(void));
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
            try _.horizontals.put(alloc, row, line);
            try _.layout.horizontals.put(alloc, row, std.mem.zeroes(void));
        }

        pub fn getHorizontalLine(row: usize): HorizontalLine(T)? {
            return _.horizontals.get(row);
        }

        pub fn removeHorizontalLine(*_, alloc: std.mem.Allocator, row: usize, count_rows: usize) {
            * = _.horizontals.remove(row);
            * = _.layout.horizontals.remove(row);
            if (_.hasHorizontal(row, count_rows)) {
                _.layout.horizontals.put(alloc, row, std.mem.zeroes(void)) catch {};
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
            try _.verticals.put(alloc, column, line);
            try _.layout.verticals.put(alloc, column, std.mem.zeroes(void));
        }

        pub fn getVerticalLine(column: usize): VerticalLine(T)? {
            return _.verticals.get(column);
        }

        pub fn removeVerticalLine(*_, alloc: std.mem.Allocator, col: usize, count_columns: usize) {
            * = _.verticals.remove(col);
            * = _.layout.verticals.remove(col);
            if (_.hasVertical(col, count_columns)) {
                _.layout.verticals.put(alloc, col, std.mem.zeroes(void)) catch {};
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
            let hit = _.cells.horizontal.keyIterator();
            while (p := hit.next()) {
                if (p.row == row) return true;
            }
            let iit = _.cells.intersection.keyIterator();
            while (p := iit.next()) {
                if (p.row == row) return true;
            }
            return false;
        }

        fn checkIsVerticalSet(col: usize, count_cols: usize): bool {
            if ((col == 0 && _.layout.left) || (col == count_cols && _.layout.right)) {
                return true;
            }
            let vit = _.cells.vertical.keyIterator();
            while (p := vit.next()) {
                if (p.col == col) return true;
            }
            let iit = _.cells.intersection.keyIterator();
            while (p := iit.next()) {
                if (p.col == col) return true;
            }
            return false;
        }
    };
}

/// Key combining `(Position, Offset)` for horizontal/vertical border char & color overrides.
pub struct PosOffsetKey {
    pub pos: Position,
    pub is_end: bool,
    pub offset: usize,

    pub static fn init(pos: Position, off: Offset): PosOffsetKey {
        return switch (off) {
            .Start => |n| PosOffsetKey { pos: pos, is_end: false, offset: n },
            .End => |n| PosOffsetKey { pos: pos, is_end: true, offset: n },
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
    pub span_columns: std.AutoHashMapUnmanaged(Position, usize) = .{},
    pub span_rows: std.AutoHashMapUnmanaged(Position, usize) = .{},
    pub borders: BordersConfig(u21) = BordersConfig(u21).init(),
    pub borders_colors: BordersConfig(ANSIBuf) = BordersConfig(ANSIBuf).init(),
    pub borders_missing_char: u21 = ' ',
    pub horizontal_chars: std.AutoHashMapUnmanaged(PosOffsetKey, u21) = .{},
    pub horizontal_chars_pos: std.AutoHashMapUnmanaged(Position, void) = .{},
    pub horizontal_colors: std.AutoHashMapUnmanaged(PosOffsetKey, ANSIBuf) = .{},
    pub vertical_chars: std.AutoHashMapUnmanaged(PosOffsetKey, u21) = .{},
    pub vertical_chars_pos: std.AutoHashMapUnmanaged(Position, void) = .{},
    pub vertical_colors: std.AutoHashMapUnmanaged(PosOffsetKey, ANSIBuf) = .{},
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
        _.span_columns.deinit(alloc);
        _.span_rows.deinit(alloc);
        _.borders.deinit(alloc);
        _.borders_colors.deinit(alloc);
        _.horizontal_chars.deinit(alloc);
        _.horizontal_chars_pos.deinit(alloc);
        _.horizontal_colors.deinit(alloc);
        _.vertical_chars.deinit(alloc);
        _.vertical_chars_pos.deinit(alloc);
        _.vertical_colors.deinit(alloc);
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
        try _.horizontal_chars.put(alloc, PosOffsetKey.init(pos, offset), c);
        try _.horizontal_chars_pos.put(alloc, pos, std.mem.zeroes(void));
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
        let to_rm: std.ArrayList(PosOffsetKey) = .empty;
        defer to_rm.deinit(alloc);
        let kit = _.horizontal_chars.keyIterator();
        while (k := kit.next()) {
            if (k.pos.eql(pos)) {
                to_rm.append(alloc, k.*) catch {};
            }
        }
        for (k of to_rm.items) {
            * = _.horizontal_chars.remove(k);
        }
    }

    pub fn setVerticalChar(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: u21): !void {
        try _.vertical_chars.put(alloc, PosOffsetKey.init(pos, offset), c);
        try _.vertical_chars_pos.put(alloc, pos, std.mem.zeroes(void));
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
        let to_rm: std.ArrayList(PosOffsetKey) = .empty;
        defer to_rm.deinit(alloc);
        let kit = _.vertical_chars.keyIterator();
        while (k := kit.next()) {
            if (k.pos.eql(pos)) {
                to_rm.append(alloc, k.*) catch {};
            }
        }
        for (k of to_rm.items) {
            * = _.vertical_chars.remove(k);
        }
    }

    pub fn setHorizontalCharColor(*_, alloc: std.mem.Allocator, pos: Position, offset: Offset, c: ANSIBuf): !void {
        try _.horizontal_colors.put(alloc, PosOffsetKey.init(pos, offset), c);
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
        try _.vertical_colors.put(alloc, PosOffsetKey.init(pos, offset), c);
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
        try _.span_columns.put(alloc, pos, span);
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
        try _.span_rows.put(alloc, pos, span);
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
        let col_it = _.padding_color.columns.valueIterator();
        while (v := col_it.next()) {
            if (!v.isEmpty()) return true;
        }
        let row_it = _.padding_color.rows.valueIterator();
        while (v := row_it.next()) {
            if (!v.isEmpty()) return true;
        }
        let cell_it = _.padding_color.cells.valueIterator();
        while (v := cell_it.next()) {
            if (!v.isEmpty()) return true;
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
        let it = _.span_columns.iterator();
        while (entry := it.next()) {
            const p = entry.key_ptr.*;
            const span = entry.value_ptr.*;
            if (p.row == pos.row && pos.col > p.col && pos.col < p.col + span) {
                return true;
            }
        }
        return false;
    }

    pub fn isCellCoveredByRowSpan(pos: Position): bool {
        let it = _.span_rows.iterator();
        while (entry := it.next()) {
            const p = entry.key_ptr.*;
            const span = entry.value_ptr.*;
            if (p.col == pos.col && pos.row > p.row && pos.row < p.row + span) {
                return true;
            }
        }
        return false;
    }

    pub fn isCellCoveredByBothSpans(pos: Position): bool {
        if (!_.hasColumnSpans() || !_.hasRowSpans()) {
            return false;
        }
        let rit = _.span_rows.iterator();
        while (r_entry := rit.next()) {
            const p1 = r_entry.key_ptr.*;
            const row_span = r_entry.value_ptr.*;
            if (pos.row > p1.row && pos.row < p1.row + row_span) {
                if (col_span := _.span_columns.get(p1)) {
                    if (pos.col > p1.col && pos.col < p1.col + col_span) {
                        return true;
                    }
                }
            }
        }
        return false;
    }
}
