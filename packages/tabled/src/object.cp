// Object selectors and locators for targeting cells, rows, columns, segments, frames,
// boolean combinations (`Not`, `And`, `Or`), and dynamic locators (`ByColumnName`, `ByCondition`,
// `ByContent`, `ByValue`, `Locator`).
// Ported from `tabled/src/settings/object/{mod.rs, cell.rs, columns.rs, frame.rs, iterator.rs, rows.rs, segment.rs, util.rs}`
// and `tabled/src/settings/location/{mod.rs, by_column_name.rs, by_condition.rs, by_content.rs, by_value.rs, locator.rs}`.

const std = @import("std");
import { Entity, Position, VecRecords } from "../../papergrid/src/index.cp";
import { ResizableRecords } from "./grid_records.cp";

/// An inclusive/exclusive range bound specification for rows or columns.
pub struct IndexRange {
    pub start: usize = 0,
    pub end: usize? = null,
    pub inclusive: bool = false,
    pub step: usize = 1,

    /// Selects all indices `0..len`.
    pub static fn full(): IndexRange {
        return IndexRange {
            .start = 0,
            .end = null,
            .inclusive = false,
            .step = 1,
        };
    }

    /// Selects `[start..end)` (exclusive upper bound).
    pub static fn range(start: usize, end: usize): IndexRange {
        return IndexRange {
            .start = start,
            .end = end,
            .inclusive = false,
            .step = 1,
        };
    }

    /// Selects `[start..=end]` (inclusive upper bound).
    pub static fn rangeInclusive(start: usize, end: usize): IndexRange {
        return IndexRange {
            .start = start,
            .end = end,
            .inclusive = true,
            .step = 1,
        };
    }

    /// Selects `[start..len)`.
    pub static fn from(start: usize): IndexRange {
        return IndexRange {
            .start = start,
            .end = null,
            .inclusive = false,
            .step = 1,
        };
    }

    /// Selects `[0..end)`.
    pub static fn to(end: usize): IndexRange {
        return IndexRange {
            .start = 0,
            .end = end,
            .inclusive = false,
            .step = 1,
        };
    }

    /// Selects `[0..=end]`.
    pub static fn toInclusive(end: usize): IndexRange {
        return IndexRange {
            .start = 0,
            .end = end,
            .inclusive = true,
            .step = 1,
        };
    }

    /// Selects a single index `idx`.
    pub static fn single(idx: usize): IndexRange {
        return IndexRange {
            .start = idx,
            .end = idx,
            .inclusive = true,
            .step = 1,
        };
    }

    /// Sets the step increment (minimum 1).
    pub fn withStep(step: usize): IndexRange {
        let copy = IndexRange {
            .start = _.start,
            .end = _.end,
            .inclusive = _.inclusive,
            .step = if (step == 0) 1 else step,
        };
        return copy;
    }

    /// Resolves the concrete half-open bounds `[lo, hi)` clamped to `max_len`.
    pub fn resolveBounds(max_len: usize): struct { lo: usize, hi: usize } {
        const lo = if (_.start > max_len) max_len else _.start;
        let hi: usize = max_len;
        if (e := _.end) {
            hi = if (_.inclusive) e + 1 else e;
            if (hi > max_len) hi = max_len;
        }
        if (hi < lo) hi = lo;
        return .{ .lo = lo, .hi = hi };
    }

    /// Returns `true` if `idx` falls within this range (taking `step` into account).
    pub fn contains(idx: usize, max_len: usize): bool {
        const b = _.resolveBounds(max_len);
        if (idx < b.lo || idx >= b.hi) return false;
        const step = if (_.step == 0) 1 else _.step;
        return ((idx - b.lo) % step) == 0;
    }
}

/// Row selector matching one or more rows.
/// Mirrors `tabled::settings::object::Rows`.
pub enum RowsTag {
    All,
    First,
    Last,
    Single,
    Range,
}

pub const Rows = union(RowsTag) {
    All: void,
    First: void,
    Last: void,
    Single: usize,
    Range: IndexRange,

    pub static fn new(r: IndexRange): Rows {
        return Rows { .Range = r };
    }

    pub static fn all(): Rows {
        return Rows { .All = std.mem.zeroes(void) };
    }

    pub static fn first(): Rows {
        return Rows { .First = std.mem.zeroes(void) };
    }

    pub static fn last(): Rows {
        return Rows { .Last = std.mem.zeroes(void) };
    }

    pub static fn single(index: usize): Rows {
        return Rows { .Single = index };
    }

    pub static fn one(index: usize): Rows {
        return Rows { .Single = index };
    }

    pub static fn from(start: usize): Rows {
        return Rows { .Range = IndexRange.from(start) };
    }

    pub static fn to(end: usize): Rows {
        return Rows { .Range = IndexRange.to(end) };
    }

    pub static fn range(start: usize, end: usize): Rows {
        return Rows { .Range = IndexRange.range(start, end) };
    }

    pub static fn rangeInclusive(start: usize, end: usize): Rows {
        return Rows { .Range = IndexRange.rangeInclusive(start, end) };
    }

    pub static fn stepBy(step: usize): Rows {
        return Rows { .Range = IndexRange.full().withStep(step) };
    }

    /// Converts to a polymorphic `Object`.
    pub fn toObject(): Object {
        return Object { .Rows = _ };
    }

    /// Appends matching `Entity` values to `out`.
    pub fn collectEntities(alloc: std.mem.Allocator, count_rows: usize, out: *std.ArrayList(Entity)): !void {
        if (count_rows == 0) return;
        switch (_) {
            .All => {
                let r: usize = 0;
                while (r < count_rows) {
                    defer r += 1;
                    try out.append(alloc, Entity.row(r));
                }
            },
            .First => {
                try out.append(alloc, Entity.row(0));
            },
            .Last => {
                try out.append(alloc, Entity.row(count_rows - 1));
            },
            .Single => |idx| {
                if (idx < count_rows) {
                    try out.append(alloc, Entity.row(idx));
                }
            },
            .Range => |rng| {
                const b = rng.resolveBounds(count_rows);
                const step = if (rng.step == 0) 1 else rng.step;
                let r = b.lo;
                while (r < b.hi) {
                    try out.append(alloc, Entity.row(r));
                    r += step;
                }
            },
        }
    }

    /// Returns `true` if `row` matches this selector.
    pub fn matchesRow(row: usize, count_rows: usize): bool {
        if (count_rows == 0 || row >= count_rows) return false;
        switch (_) {
            .All => return true,
            .First => return row == 0,
            .Last => return row == count_rows - 1,
            .Single => |idx| return row == idx,
            .Range => |rng| return rng.contains(row, count_rows),
        }
    }
};

/// Column selector matching one or more columns.
/// Mirrors `tabled::settings::object::Columns`.
pub enum ColumnsTag {
    All,
    First,
    Last,
    Single,
    Range,
}

pub const Columns = union(ColumnsTag) {
    All: void,
    First: void,
    Last: void,
    Single: usize,
    Range: IndexRange,

    pub static fn new(r: IndexRange): Columns {
        return Columns { .Range = r };
    }

    pub static fn all(): Columns {
        return Columns { .All = std.mem.zeroes(void) };
    }

    pub static fn first(): Columns {
        return Columns { .First = std.mem.zeroes(void) };
    }

    pub static fn last(): Columns {
        return Columns { .Last = std.mem.zeroes(void) };
    }

    pub static fn single(index: usize): Columns {
        return Columns { .Single = index };
    }

    pub static fn one(index: usize): Columns {
        return Columns { .Single = index };
    }

    pub static fn from(start: usize): Columns {
        return Columns { .Range = IndexRange.from(start) };
    }

    pub static fn to(end: usize): Columns {
        return Columns { .Range = IndexRange.to(end) };
    }

    pub static fn range(start: usize, end: usize): Columns {
        return Columns { .Range = IndexRange.range(start, end) };
    }

    pub static fn rangeInclusive(start: usize, end: usize): Columns {
        return Columns { .Range = IndexRange.rangeInclusive(start, end) };
    }

    pub static fn stepBy(step: usize): Columns {
        return Columns { .Range = IndexRange.full().withStep(step) };
    }

    /// Converts to a polymorphic `Object`.
    pub fn toObject(): Object {
        return Object { .Columns = _ };
    }

    /// Appends matching `Entity` values to `out`.
    pub fn collectEntities(alloc: std.mem.Allocator, count_cols: usize, out: *std.ArrayList(Entity)): !void {
        if (count_cols == 0) return;
        switch (_) {
            .All => {
                let c: usize = 0;
                while (c < count_cols) {
                    defer c += 1;
                    try out.append(alloc, Entity.column(c));
                }
            },
            .First => {
                try out.append(alloc, Entity.column(0));
            },
            .Last => {
                try out.append(alloc, Entity.column(count_cols - 1));
            },
            .Single => |idx| {
                if (idx < count_cols) {
                    try out.append(alloc, Entity.column(idx));
                }
            },
            .Range => |rng| {
                const b = rng.resolveBounds(count_cols);
                const step = if (rng.step == 0) 1 else rng.step;
                let c = b.lo;
                while (c < b.hi) {
                    try out.append(alloc, Entity.column(c));
                    c += step;
                }
            },
        }
    }

    /// Returns `true` if `col` matches this selector.
    pub fn matchesColumn(col: usize, count_cols: usize): bool {
        if (count_cols == 0 || col >= count_cols) return false;
        switch (_) {
            .All => return true,
            .First => return col == 0,
            .Last => return col == count_cols - 1,
            .Single => |idx| return col == idx,
            .Range => |rng| return rng.contains(col, count_cols),
        }
    }
};

/// Selects a single cell `(row, col)`.
/// Mirrors `tabled::settings::object::Cell`.
pub struct Cell {
    pub row: usize,
    pub col: usize,

    pub static fn new(row: usize, col: usize): Cell {
        return Cell { .row = row, .col = col };
    }

    pub static fn fromPosition(pos: Position): Cell {
        return Cell { .row = pos.row, .col = pos.col };
    }

    pub fn toPosition(): Position {
        return Position.init(_.row, _.col);
    }

    pub fn toEntity(): Entity {
        return Entity.cell(_.row, _.col);
    }

    pub fn toObject(): Object {
        return Object { .Cell = _ };
    }
}

/// Selects a rectangular 2D segment of cells `[rows] x [cols]`.
/// Mirrors `tabled::settings::object::Segment`.
pub struct Segment {
    pub rows: IndexRange = IndexRange.full(),
    pub cols: IndexRange = IndexRange.full(),

    pub static fn all(): Segment {
        return Segment {
            .rows = IndexRange.full(),
            .cols = IndexRange.full(),
        };
    }

    pub static fn new(rows: IndexRange, cols: IndexRange): Segment {
        return Segment {
            .rows = rows,
            .cols = cols,
        };
    }

    pub fn toObject(): Object {
        return Object { .Segment = _ };
    }

    pub fn collectEntities(
        alloc: std.mem.Allocator,
        count_rows: usize,
        count_cols: usize,
        out: *std.ArrayList(Entity),
    ): !void {
        if (count_rows == 0 || count_cols == 0) return;
        const rb = _.rows.resolveBounds(count_rows);
        const cb = _.cols.resolveBounds(count_cols);
        const r_step = if (_.rows.step == 0) 1 else _.rows.step;
        const c_step = if (_.cols.step == 0) 1 else _.cols.step;

        let r = rb.lo;
        while (r < rb.hi) {
            let c = cb.lo;
            while (c < cb.hi) {
                try out.append(alloc, Entity.cell(r, c));
                c += c_step;
            }
            r += r_step;
        }
    }
}

/// Selects the first row (`row == 0`).
pub struct FirstRow {
    pub static fn init(): FirstRow {
        return FirstRow {};
    }

    pub fn toObject(): Object {
        return Object { .Rows = Rows.first() };
    }
}

/// Selects the last row (`row == count_rows - 1`).
pub struct LastRow {
    pub static fn init(): LastRow {
        return LastRow {};
    }

    pub fn toObject(): Object {
        return Object { .Rows = Rows.last() };
    }
}

/// Selects the first column (`col == 0`).
pub struct FirstColumn {
    pub static fn init(): FirstColumn {
        return FirstColumn {};
    }

    pub fn toObject(): Object {
        return Object { .Columns = Columns.first() };
    }
}

/// Selects the last column (`col == count_cols - 1`).
pub struct LastColumn {
    pub static fn init(): LastColumn {
        return LastColumn {};
    }

    pub fn toObject(): Object {
        return Object { .Columns = Columns.last() };
    }
}

/// Selects the outer frame (perimeter cells: first row, last row, first column, last column).
/// Mirrors `tabled::settings::object::Frame`.
pub struct Frame {
    pub static fn init(): Frame {
        return Frame {};
    }

    pub fn toObject(): Object {
        return Object { .Frame = std.mem.zeroes(void) };
    }

    pub static fn collectEntities(
        alloc: std.mem.Allocator,
        count_rows: usize,
        count_cols: usize,
        out: *std.ArrayList(Entity),
    ): !void {
        if (count_rows == 0 || count_cols == 0) return;
        let r: usize = 0;
        while (r < count_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < count_cols) {
                defer c += 1;
                if (r == 0 || r == count_rows - 1 || c == 0 || c == count_cols - 1) {
                    try out.append(alloc, Entity.cell(r, c));
                }
            }
        }
    }
}

/// Locates columns whose header (row 0) equals `name`.
/// Mirrors `tabled::settings::location::ByColumnName`.
pub struct ByColumnName {
    pub name: []const u8,

    pub static fn new(name: []const u8): ByColumnName {
        return ByColumnName { .name = name };
    }

    pub fn toObject(): Object {
        return Object { .ByColumnName = _ };
    }

    pub fn collectEntities(alloc: std.mem.Allocator, records: *const VecRecords, out: *std.ArrayList(Entity)): !void {
        if (records.countRows() == 0) return;
        const n_cols = records.countColumns();
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            if (std.mem.eql(u8, records.getText(Position.init(0, c)), _.name)) {
                try out.append(alloc, Entity.column(c));
            }
        }
    }
}

/// Predicate function type for `ByCondition`.
pub type CellPredicate = *const fn (text: []const u8) bool;

/// Locates all cells whose text satisfies a predicate function.
/// Mirrors `tabled::settings::location::ByCondition`.
pub struct ByCondition {
    pub predicate: CellPredicate,

    pub static fn new(predicate: CellPredicate): ByCondition {
        return ByCondition { .predicate = predicate };
    }

    pub fn toObject(): Object {
        return Object { .ByCondition = _ };
    }

    pub fn collectEntities(alloc: std.mem.Allocator, records: *const VecRecords, out: *std.ArrayList(Entity)): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const txt = records.getText(Position.init(r, c));
                if (_.predicate(txt)) {
                    try out.append(alloc, Entity.cell(r, c));
                }
            }
        }
    }
}

/// Content matching mode for `ByContent`.
pub enum ContentMatchKind {
    MaxWidth,
    MinWidth,
    MaxLines,
    MinLines,
    Empty,
    NonEmpty,
}

/// Locates cells by content metrics (max/min width, max/min lines, empty/non-empty).
/// Mirrors `tabled::settings::location::ByContent`.
pub struct ByContent {
    pub kind: ContentMatchKind,

    pub static fn maxWidth(): ByContent {
        return ByContent { .kind = .MaxWidth };
    }

    pub static fn minWidth(): ByContent {
        return ByContent { .kind = .MinWidth };
    }

    pub static fn maxLines(): ByContent {
        return ByContent { .kind = .MaxLines };
    }

    pub static fn minLines(): ByContent {
        return ByContent { .kind = .MinLines };
    }

    pub static fn empty(): ByContent {
        return ByContent { .kind = .Empty };
    }

    pub static fn nonEmpty(): ByContent {
        return ByContent { .kind = .NonEmpty };
    }

    pub fn toObject(): Object {
        return Object { .ByContent = _ };
    }

    pub fn collectEntities(alloc: std.mem.Allocator, records: *const VecRecords, out: *std.ArrayList(Entity)): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        if (n_rows == 0 || n_cols == 0) return;

        switch (_.kind) {
            .Empty => {
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.getText(Position.init(r, c)).len == 0) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .NonEmpty => {
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.getText(Position.init(r, c)).len > 0) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .MaxWidth => {
                let best: usize = 0;
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const w = records.getWidth(Position.init(r, c));
                        if (w > best) best = w;
                    }
                }
                r = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.getWidth(Position.init(r, c)) == best) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .MinWidth => {
                let best: usize = std.math.maxInt(usize);
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const w = records.getWidth(Position.init(r, c));
                        if (w < best) best = w;
                    }
                }
                r = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.getWidth(Position.init(r, c)) == best) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .MaxLines => {
                let best: usize = 0;
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const l = records.countLines(Position.init(r, c));
                        if (l > best) best = l;
                    }
                }
                r = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.countLines(Position.init(r, c)) == best) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .MinLines => {
                let best: usize = std.math.maxInt(usize);
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const l = records.countLines(Position.init(r, c));
                        if (l < best) best = l;
                    }
                }
                r = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (records.countLines(Position.init(r, c)) == best) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
        }
    }
}

/// Locates cells whose text equals (or contains) a specific string value.
/// Mirrors `tabled::settings::location::ByValue`.
pub struct ByValue {
    pub value: []const u8,
    pub substring: bool = false,

    pub static fn exact(value: []const u8): ByValue {
        return ByValue { .value = value, .substring = false };
    }

    pub static fn contains(value: []const u8): ByValue {
        return ByValue { .value = value, .substring = true };
    }

    pub fn toObject(): Object {
        return Object { .ByValue = _ };
    }

    pub fn collectEntities(alloc: std.mem.Allocator, records: *const VecRecords, out: *std.ArrayList(Entity)): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const txt = records.getText(Position.init(r, c));
                const matched = if (_.substring)
                    std.mem.indexOf(u8, txt, _.value) != null
                else
                    std.mem.eql(u8, txt, _.value);
                if (matched) {
                    try out.append(alloc, Entity.cell(r, c));
                }
            }
        }
    }
}

/// Convenience factory for dynamic locators.
/// Mirrors `tabled::settings::location::Locator`.
pub struct Locator {
    pub static fn byColumnName(name: []const u8): Object {
        return ByColumnName.new(name).toObject();
    }

    pub static fn byCondition(predicate: CellPredicate): Object {
        return ByCondition.new(predicate).toObject();
    }

    pub static fn byContent(kind: ContentMatchKind): Object {
        return (ByContent { .kind = kind }).toObject();
    }

    pub static fn byValue(value: []const u8): Object {
        return ByValue.exact(value).toObject();
    }

    pub static fn bySubstring(value: []const u8): Object {
        return ByValue.contains(value).toObject();
    }
}

/// Polymorphic cell/row/column/region selector supporting boolean composition (`Not`, `And`, `Or`).
/// Mirrors `tabled::settings::object::Object`.
pub enum ObjectTag {
    Global,
    Rows,
    Columns,
    Cell,
    Segment,
    Frame,
    ByColumnName,
    ByCondition,
    ByContent,
    ByValue,
    Not,
    And,
    Or,
}

pub const ObjectPair = struct {
    pub lhs: *const Object,
    pub rhs: *const Object,
};

pub const Object = union(ObjectTag) {
    Global: void,
    Rows: Rows,
    Columns: Columns,
    Cell: Cell,
    Segment: Segment,
    Frame: void,
    ByColumnName: ByColumnName,
    ByCondition: ByCondition,
    ByContent: ByContent,
    ByValue: ByValue,
    Not: *const Object,
    And: ObjectPair,
    Or: ObjectPair,

    pub static fn global(): Object {
        return Object { .Global = std.mem.zeroes(void) };
    }

    pub static fn rows(r: Rows): Object {
        return Object { .Rows = r };
    }

    pub static fn columns(c: Columns): Object {
        return Object { .Columns = c };
    }

    pub static fn cell(row: usize, col: usize): Object {
        return Object { .Cell = Cell.new(row, col) };
    }

    pub static fn segment(s: Segment): Object {
        return Object { .Segment = s };
    }

    pub static fn frame(): Object {
        return Object { .Frame = std.mem.zeroes(void) };
    }

    pub static fn notObj(inner: *const Object): Object {
        return Object { .Not = inner };
    }

    pub static fn andObj(lhs: *const Object, rhs: *const Object): Object {
        return Object { .And = ObjectPair { .lhs = lhs, .rhs = rhs } };
    }

    pub static fn orObj(lhs: *const Object, rhs: *const Object): Object {
        return Object { .Or = ObjectPair { .lhs = lhs, .rhs = rhs } };
    }

    /// Collects all `Entity` targets matching this `Object` against `records`.
    pub fn collectEntities(
        alloc: std.mem.Allocator,
        records: *const VecRecords,
        out: *std.ArrayList(Entity),
    ): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        switch (_) {
            .Global => {
                try out.append(alloc, Entity.global());
            },
            .Rows => |r| {
                try r.collectEntities(alloc, n_rows, out);
            },
            .Columns => |c| {
                try c.collectEntities(alloc, n_cols, out);
            },
            .Cell => |cell_val| {
                if (cell_val.row < n_rows && cell_val.col < n_cols) {
                    try out.append(alloc, cell_val.toEntity());
                }
            },
            .Segment => |seg| {
                try seg.collectEntities(alloc, n_rows, n_cols, out);
            },
            .Frame => {
                try Frame.collectEntities(alloc, n_rows, n_cols, out);
            },
            .ByColumnName => |bcn| {
                try bcn.collectEntities(alloc, records, out);
            },
            .ByCondition => |bc| {
                try bc.collectEntities(alloc, records, out);
            },
            .ByContent => |bct| {
                try bct.collectEntities(alloc, records, out);
            },
            .ByValue => |bv| {
                try bv.collectEntities(alloc, records, out);
            },
            .Not => |inner| {
                let excluded = try inner.collectPositions(alloc, records);
                defer excluded.deinit(alloc);
                let ex_set: std.AutoHashMapUnmanaged(Position, void) = .{};
                defer ex_set.deinit(alloc);
                for (p of excluded.items) {
                    try ex_set.put(alloc, p, std.mem.zeroes(void));
                }
                let r: usize = 0;
                while (r < n_rows) {
                    defer r += 1;
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        const pos = Position.init(r, c);
                        if (ex_set.get(pos) == null) {
                            try out.append(alloc, Entity.cell(r, c));
                        }
                    }
                }
            },
            .And => |pair| {
                let lhs_pos = try pair.lhs.collectPositions(alloc, records);
                defer lhs_pos.deinit(alloc);
                let rhs_pos = try pair.rhs.collectPositions(alloc, records);
                defer rhs_pos.deinit(alloc);

                let rhs_set: std.AutoHashMapUnmanaged(Position, void) = .{};
                defer rhs_set.deinit(alloc);
                for (p of rhs_pos.items) {
                    try rhs_set.put(alloc, p, std.mem.zeroes(void));
                }
                let seen: std.AutoHashMapUnmanaged(Position, void) = .{};
                defer seen.deinit(alloc);
                for (p of lhs_pos.items) {
                    if (rhs_set.get(p) != null && seen.get(p) == null) {
                        try seen.put(alloc, p, std.mem.zeroes(void));
                        try out.append(alloc, Entity.cell(p.row, p.col));
                    }
                }
            },
            .Or => |pair| {
                let lhs_pos = try pair.lhs.collectPositions(alloc, records);
                defer lhs_pos.deinit(alloc);
                let rhs_pos = try pair.rhs.collectPositions(alloc, records);
                defer rhs_pos.deinit(alloc);

                let seen: std.AutoHashMapUnmanaged(Position, void) = .{};
                defer seen.deinit(alloc);
                for (p of lhs_pos.items) {
                    if (seen.get(p) == null) {
                        try seen.put(alloc, p, std.mem.zeroes(void));
                        try out.append(alloc, Entity.cell(p.row, p.col));
                    }
                }
                for (p of rhs_pos.items) {
                    if (seen.get(p) == null) {
                        try seen.put(alloc, p, std.mem.zeroes(void));
                        try out.append(alloc, Entity.cell(p.row, p.col));
                    }
                }
            },
        }
    }

    /// Expands all matched entities into concrete unique `Position` coordinates.
    pub fn collectPositions(alloc: std.mem.Allocator, records: *const VecRecords): !std.ArrayList(Position) {
        let entities: std.ArrayList(Entity) = .empty;
        defer entities.deinit(alloc);
        try _.collectEntities(alloc, records, &entities);

        let positions: std.ArrayList(Position) = .empty;
        errdefer positions.deinit(alloc);
        let seen: std.AutoHashMapUnmanaged(Position, void) = .{};
        defer seen.deinit(alloc);

        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        for (ent of entities.items) {
            let it = ent.iter(n_rows, n_cols);
            while (pos := it.next()) {
                if (seen.get(pos) == null) {
                    try seen.put(alloc, pos, std.mem.zeroes(void));
                    try positions.append(alloc, pos);
                }
            }
        }
        return positions;
    }

    /// Collects all distinct row indices referenced by this `Object`.
    pub fn collectRows(alloc: std.mem.Allocator, records: *const VecRecords): !std.ArrayList(usize) {
        let entities: std.ArrayList(Entity) = .empty;
        defer entities.deinit(alloc);
        try _.collectEntities(alloc, records, &entities);

        let rows_out: std.ArrayList(usize) = .empty;
        errdefer rows_out.deinit(alloc);
        let seen: std.AutoHashMapUnmanaged(usize, void) = .{};
        defer seen.deinit(alloc);

        const n_rows = records.countRows();
        for (ent of entities.items) {
            switch (ent) {
                .Global => {
                    let r: usize = 0;
                    while (r < n_rows) {
                        defer r += 1;
                        if (seen.get(r) == null) {
                            try seen.put(alloc, r, std.mem.zeroes(void));
                            try rows_out.append(alloc, r);
                        }
                    }
                },
                .Row => |r| {
                    if (r < n_rows && seen.get(r) == null) {
                        try seen.put(alloc, r, std.mem.zeroes(void));
                        try rows_out.append(alloc, r);
                    }
                },
                .Cell => |p| {
                    if (p.row < n_rows && seen.get(p.row) == null) {
                        try seen.put(alloc, p.row, std.mem.zeroes(void));
                        try rows_out.append(alloc, p.row);
                    }
                },
                .Column => {},
            }
        }
        return rows_out;
    }

    /// Collects all distinct column indices referenced by this `Object`.
    pub fn collectColumns(alloc: std.mem.Allocator, records: *const VecRecords): !std.ArrayList(usize) {
        let entities: std.ArrayList(Entity) = .empty;
        defer entities.deinit(alloc);
        try _.collectEntities(alloc, records, &entities);

        let cols_out: std.ArrayList(usize) = .empty;
        errdefer cols_out.deinit(alloc);
        let seen: std.AutoHashMapUnmanaged(usize, void) = .{};
        defer seen.deinit(alloc);

        const n_cols = records.countColumns();
        for (ent of entities.items) {
            switch (ent) {
                .Global => {
                    let c: usize = 0;
                    while (c < n_cols) {
                        defer c += 1;
                        if (seen.get(c) == null) {
                            try seen.put(alloc, c, std.mem.zeroes(void));
                            try cols_out.append(alloc, c);
                        }
                    }
                },
                .Column => |c| {
                    if (c < n_cols && seen.get(c) == null) {
                        try seen.put(alloc, c, std.mem.zeroes(void));
                        try cols_out.append(alloc, c);
                    }
                },
                .Cell => |p| {
                    if (p.col < n_cols && seen.get(p.col) == null) {
                        try seen.put(alloc, p.col, std.mem.zeroes(void));
                        try cols_out.append(alloc, p.col);
                    }
                },
                .Row => {},
            }
        }
        return cols_out;
    }
};
