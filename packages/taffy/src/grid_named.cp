// Source: 1:1 port from vendor/taffy/src/compute/grid/types/named.rs
// Pure CP resolver for CSS Grid named grid lines, `grid-template-areas`,
// `<custom-ident>` / `<integer> <custom-ident>` / `span <integer> <custom-ident>`,
// and `repeat()` named line expansion.
// Code for resolving name grid lines and areas

import { ManagedVec } from "cap:col";
import { Line } from "./geometry.cp";
import { GridPlacement, GridTemplateArea, NamedGridLine } from "./style.cp";

pub const MAX_NAMED_GRID_TRACKS: u16 = 1000;

// Axis of a named grid area (`row` or `column`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridAreaAxis: u8 {
    Row = 0,
    Column = 1,
}

// Edge of a named grid area (`start` or `end`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridAreaEnd: u8 {
    Start = 0,
    End = 1,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridAreaDef {
    name: []const u8 = "",
    row_start: u16 = 0,
    row_end: u16 = 0,
    column_start: u16 = 0,
    column_end: u16 = 0,
}

/// The one-indexed positions of the first line that starts and ends a named grid area
/// in each axis (0 means no such line exists).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AreaLines {
    // The first line that starts the area in the row axis
    row_start: u32 = 0,
    // The first line that ends the area in the row axis
    row_end: u32 = 0,
    // The first line that starts the area in the column axis
    column_start: u32 = 0,
    // The first line that ends the area in the column axis
    column_end: u32 = 0,

    // The line for the passed edge of the area (if there is one)
    // The names of the line with the passed 0-indexed line index.
    // Returns an empty slice if the line has no names or the index is out of range.
    pub fn line(axis: GridAreaAxis, end: GridAreaEnd): u32? {
        const val: u32 = switch (axis) {
            .Row => switch (end) {
                .Start => _.row_start,
                .End => _.row_end,
            },
            .Column => switch (end) {
                .Start => _.column_start,
                .End => _.column_end,
            },
        };
        if (val == 0) return null;
        return val;
    }

    pub fn setLine(*_, axis: GridAreaAxis, end: GridAreaEnd, val: u32) {
        switch (axis) {
            .Row => switch (end) {
                .Start => _.row_start = val,
                .End => _.row_end = val,
            },
            .Column => switch (end) {
                .Start => _.column_start = val,
                .End => _.column_end = val,
            },
        }
    }

    pub fn getLineRaw(axis: GridAreaAxis, end: GridAreaEnd): u32 {
        return switch (axis) {
            .Row => switch (end) {
                .Start => _.row_start,
                .End => _.row_end,
            },
            .Column => switch (end) {
                .Start => _.column_start,
                .End => _.column_end,
            },
        };
    }
}

// Discriminator for `NamedGridPlacement` matching CSS Grid `<grid-line>` syntax.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NamedGridPlacementKind: u8 {
    Auto = 0,
    Line = 1,
    NamedLine = 2,
    Span = 3,
    NamedSpan = 4,
}

/// Full CSS Grid placement supporting named lines and named spans.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedGridPlacement {
    kind: NamedGridPlacementKind = .Auto,
    line_num: i16 = 0,
    span_count: u16 = 1,
    name: []const u8 = "",

    pub static fn auto(): NamedGridPlacement {
        return NamedGridPlacement{ kind: .Auto };
    }

    pub static fn line(n: i16): NamedGridPlacement {
        return NamedGridPlacement{ kind: .Line, line_num: n };
    }

    pub static fn namedLine(ident: []const u8, idx: i16): NamedGridPlacement {
        return NamedGridPlacement{ kind: .NamedLine, line_num: idx, name: ident };
    }

    pub static fn span(n: u16): NamedGridPlacement {
        return NamedGridPlacement{ kind: .Span, span_count: n };
    }

    pub static fn namedSpan(ident: []const u8, n: u16): NamedGridPlacement {
        return NamedGridPlacement{ kind: .NamedSpan, span_count: n, name: ident };
    }
}

// Discriminator for `ResolvedGridPlacement` (numeric-only after resolving named lines/spans).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ResolvedGridPlacementKind: u8 {
    Auto = 0,
    Line = 1,
    Span = 2,
}

/// Numeric-only placement produced after resolving named lines & spans.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResolvedGridPlacement {
    kind: ResolvedGridPlacementKind = .Auto,
    line_num: i16 = 0,
    span_count: u16 = 1,

    pub static fn auto(): ResolvedGridPlacement {
        return ResolvedGridPlacement{ kind: .Auto };
    }

    pub static fn line(n: i16): ResolvedGridPlacement {
        return ResolvedGridPlacement{ kind: .Line, line_num: n };
    }

    pub static fn span(n: u16): ResolvedGridPlacement {
        return ResolvedGridPlacement{ kind: .Span, span_count: n };
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ResolvedLinePair {
    start: ResolvedGridPlacement = ResolvedGridPlacement.auto(),
    end: ResolvedGridPlacement = ResolvedGridPlacement.auto(),
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedLinePair {
    start: NamedGridPlacement = NamedGridPlacement.auto(),
    end: NamedGridPlacement = NamedGridPlacement.auto(),
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitAreaEdge {
    area_name: []const u8 = "",
    end: GridAreaEnd = .Start,
}

/// Split `<area-name>-start` or `<area-name>-end` into area name + edge.
// Split a line name of the form `<area-name>-start` or `<area-name>-end` into the area name and the edge
pub fn splitAreaEdgeName(name: []const u8): SplitAreaEdge? {
    // Named lines and their one-indexed positions
    // The edges of named grid areas (in both axes)
    if (name.len > 6 && std.mem.eql(u8, name[name.len - 6 ..], "-start")) {
        // The axis being resolved
        return SplitAreaEdge{
            area_name: name[0 .. name.len - 6],
            end: .Start,
        };
    }
    if (name.len > 4 && std.mem.eql(u8, name[name.len - 4 ..], "-end")) {
        return SplitAreaEdge{
            area_name: name[0 .. name.len - 4],
            end: .End,
        };
    }
    return null;
}

/// Convert 1-based CSS Grid line number (in explicit grid) to OriginZero coordinates.
// The named line maps store lines as 1-based "CSS Grid Line" numbers (which are always within the
// explicit grid). Convert one to OriginZero coordinates.
fn ozLine(line_1based: u32): i32 {
    return (line_1based as i32) - 1;
}

fn clampI16(v: i32): i16 {
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return v as i16;
}

/// Convert CSS Grid line (`1..`, `-1..`) to OriginZero coordinates.
// The line at the end edge of the explicit grid
pub fn gridLineToOriginZero(grid_line: i16, explicit_track_count: u16): i16 {
    const explicit_line_count: i32 = (explicit_track_count as i32) + 1;
    if (grid_line > 0) {
        return clampI16((grid_line as i32) - 1);
    } else if (grid_line < 0) {
        return clampI16((grid_line as i32) + explicit_line_count);
    } else {
        return 0;
    }
}

/// Convert OriginZero coordinate back to 1-based CSS Grid line number.
pub fn originZeroToGridLine(oz: i16, explicit_track_count: u16): i16 {
    * = explicit_track_count;
    if (oz >= 0) {
        return clampI16((oz as i32) + 1);
    }
    return oz;
}

pub struct NamedLineEntry {
    // Create an empty `GridLineNames` with pre-allocated capacity
    name: []const u8 = "",
    positions: ManagedVec<u32>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.positions.deinit();
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedAreaEntry {
    name: []const u8 = "",
    lines: AreaLines = AreaLines{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineNamePairRecord {
    line: u32 = 0,
    name: []const u8 = "",
}

fn sortAndDedupU32(list: *ManagedVec<u32>) {
    const n = list.items.len;
    if (n <= 1) return;
    // Insertion sort (small lists of line positions per name)
    let i: usize = 1;
    while (i < n) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0 && list.items[j - 1] > key) : (j -= 1) {
            list.items[j] = list.items[j - 1];
        }
        list.items[j] = key;
    }
    // Dedup in place
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < n) : (read_idx += 1) {
        if (list.items[read_idx] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
    }
    list.truncate(write_idx);
}

/// Complete CSS Grid named line & `grid-template-areas` resolver.
// Resolver that takes grid lines names and area names as input and can then be used to
// resolve line names of grid placement properties into line numbers.
pub struct NamedLineResolver {
    alloc: std.mem.Allocator,
    // Map of row line names to line numbers. Each line name may correspond to multiple lines
    // so we store a `SmallVec`
    // Number of (unnamed, implicit) lines remaining before the stored lines
    // Number of (unnamed, implicit) lines remaining after the stored lines
    row_lines: ManagedVec<NamedLineEntry>,
    // Map of column line names to line numbers. Each line name may correspond to multiple lines
    // so we store a `SmallVec`
    column_lines: ManagedVec<NamedLineEntry>,
    // Map of area names to the lines of the area's edges
    // Whether the axis has any named lines at all
    areas: ManagedVec<NamedAreaEntry>,
    // The (1-indexed line number, name) pairs of every column line named in the track template,
    // in source order (excludes the implicit names generated by `grid-template-areas`)
    column_line_name_pairs: ManagedVec<LineNamePairRecord>,
    // The (1-indexed line number, name) pairs of every row line named in the track template,
    // in source order (excludes the implicit names generated by `grid-template-areas`)
    // Whether the current (last) line already contains the passed name
    row_line_name_pairs: ManagedVec<LineNamePairRecord>,
    // Number of columns implied by grid area definitions
    area_column_count: u16 = 0,
    // Number of rows implied by grid area definitions
    area_row_count: u16 = 0,
    // The number of explicit columns in the grid. This is an *input* to the `NamedLineResolver` and is
    // used when computing the fallback line when a non-existent named line is specified.
    explicit_column_count: u16 = 0,
    // The number of explicit rows in the grid. This is an *input* to the `NamedLineResolver` and is
    // used when computing the fallback line when a non-existent named line is specified.
    explicit_row_count: u16 = 0,

    // Create and initialise a new `NamedLineResolver`
    pub static fn init(alloc: std.mem.Allocator): NamedLineResolver {
        // Line name sets are positional: set `i` names the `i`th line of each
        // repetition, and the final line name set of each repetition collapses
        // with the first line name set of the following one. An empty list means
        // the repetition's lines are unnamed; any other length must be exactly
        // `track_count + 1` (one set per line, including both edge lines).
        // Names for lines beyond the maximum track limit are never resolvable:
        // stop generating them (the explicit grid is clamped to MAX_GRID_TRACKS)
        // Last line name set collapses with following line name set
        // Line name sets are positional: set `i` names the `i`th line of each
        // repetition, and the final line name set of each repetition collapses
        // with the first line name set of the following one. An empty list means
        // the repetition's lines are unnamed; any other length must be exactly
        // `track_count + 1` (one set per line, including both edge lines).
        // Names for lines beyond the maximum track limit are never resolvable:
        // stop generating them (the explicit grid is clamped to MAX_GRID_TRACKS)
        // Last line name set collapses with following line name set
        return NamedLineResolver{
            alloc: alloc,
            row_lines: ManagedVec<NamedLineEntry>.init(alloc),
            column_lines: ManagedVec<NamedLineEntry>.init(alloc),
            areas: ManagedVec<NamedAreaEntry>.init(alloc),
            column_line_name_pairs: ManagedVec<LineNamePairRecord>.init(alloc),
            row_line_name_pairs: ManagedVec<LineNamePairRecord>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        for (*e of _.row_lines.items) {
            e.deinit(_.alloc);
        }
        _.row_lines.deinit();
        for (*e of _.column_lines.items) {
            e.deinit(_.alloc);
        }
        _.column_lines.deinit();
        _.areas.deinit();
        _.column_line_name_pairs.deinit();
        _.row_line_name_pairs.deinit();
    }

    pub fn setExplicitTrackCounts(*_, explicit_cols: u16, explicit_rows: u16) {
        _.explicit_column_count = explicit_cols;
        // Set the number of rows in the explicit grid
        _.explicit_row_count = explicit_rows;
    }

    // Get the number of columns defined by the grid areas
    pub fn areaColumnCount(): u16 {
        return _.area_column_count;
    }

    // Get the number of rows defined by the grid areas
    pub fn areaRowCount(): u16 {
        return _.area_row_count;
    }

    fn findAreaIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.areas.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.areas.items[i].name, name)) return i;
        }
        return null;
    }

    fn findLineEntryIndex(axis: GridAreaAxis, name: []const u8): usize? {
        const list = switch (axis) {
            .Row => _.row_lines.items,
            .Column => _.column_lines.items,
        };
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            if (std.mem.eql(u8, list[i].name, name)) return i;
        }
        return null;
    }

    /// Register a `grid-template-areas` definition.
    pub fn addArea(*_, area: GridAreaDef): void! {
        if (area.column_end > 1 && (area.column_end - 1) > _.area_column_count) {
            _.area_column_count = area.column_end - 1;
        }
        if (area.row_end > 1 && (area.row_end - 1) > _.area_row_count) {
            _.area_row_count = area.row_end - 1;
        }
        const al = AreaLines{
            row_start: area.row_start as u32,
            row_end: area.row_end as u32,
            column_start: area.column_start as u32,
            column_end: area.column_end as u32,
        };
        if (idx := _.findAreaIndex(area.name)) {
            _.areas.items[idx].lines = al;
        } else {
            _.areas.push(NamedAreaEntry{
                name: area.name,
                lines: al,
            })?;
        }
    }

    /// Parse CSS `grid-template-areas` string rows (e.g. `["a a b", "c . b"]`) into areas.
    pub fn addTemplateAreaRows(*_, rows: []const []const u8): void! {
        if (rows.len == 0) return;
        const row_count: u16 = if (rows.len > MAX_NAMED_GRID_TRACKS) MAX_NAMED_GRID_TRACKS else rows.len as u16;
        if (row_count > _.area_row_count) _.area_row_count = row_count;

        let r: usize = 0;
        while (r < row_count) : (r += 1) {
            const row_str = rows[r];
            let pos: usize = 0;
            let col: u16 = 0;
            while (pos < row_str.len) {
                while (pos < row_str.len && (row_str[pos] == ' ' || row_str[pos] == '\t')) : (pos += 1) {}
                if (pos >= row_str.len) break;
                const start = pos;
                while (pos < row_str.len && row_str[pos] != ' ' && row_str[pos] != '\t') : (pos += 1) {}
                const tok = row_str[start..pos];
                col += 1;
                if (col > _.area_column_count) _.area_column_count = col;

                // Skip unnamed `.` cells
                let all_dots = true;
                let k: usize = 0;
                while (k < tok.len) : (k += 1) {
                    if (tok[k] != '.') {
                        all_dots = false;
                        break;
                    }
                }
                if (all_dots) continue;

                const r_start: u32 = (r as u32) + 1;
                const r_end: u32 = (r as u32) + 2;
                const c_start: u32 = col as u32;
                const c_end: u32 = (col as u32) + 1;

                if (idx := _.findAreaIndex(tok)) {
                    let existing = _.areas.items[idx].lines;
                    if (existing.row_start == 0 || r_start < existing.row_start) existing.row_start = r_start;
                    if (r_end > existing.row_end) existing.row_end = r_end;
                    if (existing.column_start == 0 || c_start < existing.column_start) existing.column_start = c_start;
                    if (c_end > existing.column_end) existing.column_end = c_end;
                    _.areas.items[idx].lines = existing;
                } else {
                    _.areas.push(NamedAreaEntry{
                        name: tok,
                        // The one-indexed positions of the first line that starts and the first line that ends a named grid area in
                        // each axis, i.e. the first line named `<area-name>-start`/`<area-name>-end` (explicitly or by
                        // `grid-template-areas`). A value of 0 means that there is no such line.
                        lines: AreaLines{
                            row_start: r_start,
                            row_end: r_end,
                            column_start: c_start,
                            column_end: c_end,
                        },
                    })?;
                }
            }
        }
    }

    /// Upsert an explicit named grid line (1-based line number), synchronizing implicit
    /// `<area-name>-start` / `<area-name>-end` area edges just like Taffy's `upsert_line_name_map`.
    pub fn addNamedLine(*_, axis: GridAreaAxis, line_name: []const u8, line_1based: u32): void! {
        if (line_1based == 0 || line_1based > (MAX_NAMED_GRID_TRACKS as u32) + 1) return;

        switch (axis) {
            .Row => _.row_line_name_pairs.push(LineNamePairRecord{ line: line_1based, name: line_name })?,
            .Column => _.column_line_name_pairs.push(LineNamePairRecord{ line: line_1based, name: line_name })?,
        }

        // A line named `foo-start` or `foo-end` is also an edge of the (implicitly) named area `foo`. Record it as such
        // if it is the first such line. If `foo` is also an area defined by `grid-template-areas`, then the line which
        // that area generated also has this name.
        let area_line: u32 = 0;
        if (edge_info := splitAreaEdgeName(line_name)) {
            let a_idx: usize = 0;
            if (found := _.findAreaIndex(edge_info.area_name)) {
                a_idx = found;
            } else {
                a_idx = _.areas.items.len;
                _.areas.push(NamedAreaEntry{
                    name: edge_info.area_name,
                    lines: AreaLines{},
                })?;
            }
            const cur = _.areas.items[a_idx].lines.getLineRaw(axis, edge_info.end);
            // Until this entry is created, the only line that can have been recorded for this edge is the area's own
            area_line = cur;
            const next_val = if (cur == 0) line_1based else (if (cur < line_1based) cur else line_1based);
            _.areas.items[a_idx].lines.setLine(axis, edge_info.end, next_val);
        }

        let target_list = switch (axis) {
            .Row => *_.row_lines,
            .Column => *_.column_lines,
        };

        if (idx := _.findLineEntryIndex(axis, line_name)) {
            target_list.items[idx].positions.push(line_1based)?;
        } else {
            target_list.push(NamedLineEntry{
                name: line_name,
                positions: ManagedVec<u32>.init(_.alloc),
            })?;
            const last_idx = target_list.items.len - 1;
            if (area_line != 0 && area_line != line_1based) {
                target_list.items[last_idx].positions.push(area_line)?;
            }
            target_list.items[last_idx].positions.push(line_1based)?;
        }
    }

    /// Expand a `repeat(count, [names0] track0 [names1] ...)` into explicit named lines.
    pub fn addRepeatedLineNames(
        *_,
        axis: GridAreaAxis,
        start_line_1based: u32,
        repeat_count: u16,
        track_count: u16,
        line_name_sets: []const []const []const u8,
    ): u32! {
        // Start a new (initially empty) line
        let cur = start_line_1based;
        if (repeat_count == 0) return cur;
        let rep: u16 = 0;
        while (rep < repeat_count) : (rep += 1) {
            let s_idx: usize = 0;
            while (s_idx < line_name_sets.len) : (s_idx += 1) {
                const line_num = cur + (s_idx as u32);
                // Append a name to the current (last) line
                // The flat name storage being iterated over
                const names = line_name_sets[s_idx];
                let n_idx: usize = 0;
                while (n_idx < names.len) : (n_idx += 1) {
                    _.addNamedLine(axis, names[n_idx], line_num)?;
                }
            }
            cur += track_count as u32;
            if (cur > MAX_NAMED_GRID_TRACKS as u32) break;
        }
        return if (cur > 0) cur - 1 else 0;
    }

    /// Finalize (sort & dedup) all line position arrays before resolution queries.
    pub fn finalize(*_) {
        for (*e of _.column_lines.items) {
            sortAndDedupU32(*e.positions);
        }
        for (*e of _.row_lines.items) {
            sortAndDedupU32(*e.positions);
        }
    }

    // The line for the passed edge of the named grid area in this axis (if there is one)
    // Map from the name of a grid area to the lines of its edges.
    //
    // This is how the `<area-name>-start` and `<area-name>-end` line names that `grid-template-areas` implicitly
    // generates are represented: storing them as line names would require allocating a string for each of them.
    // Utility function to create or update an entry in a line name map
    //
    // `areas` must already contain the edges of the areas defined by `grid-template-areas`
    fn areaLine(axis: GridAreaAxis, area_name: []const u8, end: GridAreaEnd): u32? {
        // The key is only created if the area is not already in the map
        if (idx := _.findAreaIndex(area_name)) {
            return _.areas.items[idx].lines.line(axis, end);
        }
        return null;
    }

    fn explicitTrackCount(axis: GridAreaAxis): u16 {
        return switch (axis) {
            .Row => _.explicit_row_count,
            // Set the number of columns in the explicit grid
            .Column => _.explicit_column_count,
        };
    }

    // The one-indexed line positions of a single grid line name. Inline capacity of 4 keeps the
    // type the same size as `Vec<u32>` (24 bytes) while avoiding a heap allocation for names
    // mapping to at most 4 lines (the common case)
    // Map from a grid line name to its one-indexed line positions
    // Named line lookup used to resolve arbitrary grid placements
    fn findLinesNamed(axis: GridAreaAxis, name: []const u8, fallback_buf: *[1]u32): []const u32 {
        // The sorted line numbers of the lines with the passed name
        //
        // A line generated by a grid area is included in the lines of its name if any line has been explicitly
        // given the same name. Otherwise it is found from the area's edges.
        if (idx := _.findLineEntryIndex(axis, name)) {
            return switch (axis) {
                .Row => _.row_lines.items[idx].positions.items,
                .Column => _.column_lines.items[idx].positions.items,
            };
        }
        if (edge_info := splitAreaEdgeName(name)) {
            if (line_val := _.areaLine(axis, edge_info.area_name, edge_info.end)) {
                fallback_buf[0] = line_val;
                return fallback_buf[0..1];
            }
        }
        return fallback_buf[0..0];
    }

    /// Find the `n`th line (1-based count) searching forwards from `first_line_oz`.
    /// Implicit lines beyond the explicit grid match every name per CSS Grid L2 spec.
    // Find the `n`th line in `lines` (searching forwards) that is not before `first_line`.
    //
    // If there are not enough such lines, then all implicit lines after the explicit grid are
    // assumed to be in `lines` for the purpose of counting
    //
    // <https://drafts.csswg.org/css-grid-2/#grid-placement-int>
    fn nthLineForwards(axis: GridAreaAxis, lines: []const u32, first_line_oz: i16, n: i32): i16 {
        const first: i32 = if (first_line_oz > 0) first_line_oz as i32 else 0;
        const last_explicit: i32 = _.explicitTrackCount(axis) as i32;

        let part: usize = 0;
        while (part < lines.len && ozLine(lines[part]) < first) : (part += 1) {}
        const tail = lines[part..];

        const n_pos: usize = if (n > 0) n as usize else 1;
        if (n_pos <= tail.len) {
            return clampI16(ozLine(tail[n_pos - 1]));
        }
        const base = if (first > last_explicit + 1) first else last_explicit + 1;
        const result = base + (n - (tail.len as i32)) - 1;
        return clampI16(result);
    }

    /// Find the `n`th line (1-based count) searching backwards from `last_line_oz`.
    /// Implicit lines before the explicit grid match every name per CSS Grid L2 spec.
    // Find the `n`th line in `lines` (searching backwards) that is not after `last_line`.
    //
    // If there are not enough such lines, then all implicit lines before the explicit grid are
    // assumed to be in `lines` for the purpose of counting
    //
    // <https://drafts.csswg.org/css-grid-2/#grid-placement-int>
    fn nthLineBackwards(axis: GridAreaAxis, lines: []const u32, last_line_oz: i16, n: i32): i16 {
        const last_explicit: i32 = _.explicitTrackCount(axis) as i32;
        const last: i32 = if ((last_line_oz as i32) < last_explicit) last_line_oz as i32 else last_explicit;

        let part: usize = 0;
        while (part < lines.len && ozLine(lines[part]) <= last) : (part += 1) {}
        const head = lines[0..part];

        const n_pos: usize = if (n > 0) n as usize else 1;
        if (head.len >= n_pos) {
            return clampI16(ozLine(head[head.len - n_pos]));
        }
        const base = if (last < -1) last else -1;
        const result = base - (n - (head.len as i32)) + 1;
        return clampI16(result);
    }

    /// Resolve `<custom-ident>` or `<integer> <custom-ident>` into a CSS Grid line number.
    // Resolve the grid line for a named grid line (`<custom-ident>` or `<integer> <custom-ident>`).
    // An index of 0 is used to represent "no index specified".
    //
    // <https://drafts.csswg.org/css-grid-2/#line-placement>
    pub fn findNamedLine(axis: GridAreaAxis, name: []const u8, idx: i16, end: GridAreaEnd): i16 {
        const track_count = _.explicitTrackCount(axis);
        // A `<custom-ident>` on its own first attempts to match the edge of a named grid area:
        // the first line named `<custom-ident>-start` (or `<custom-ident>-end` for an end line).
        // Otherwise it is treated as if the integer 1 had been specified along with it.
        if (idx == 0) {
            // Move the row and column line-name maps into the detailed grid information, and return the grid area map
            // for the same purpose
            if (first_line := _.areaLine(axis, name, end)) {
                return originZeroToGridLine(clampI16(ozLine(first_line)), track_count);
            }
        }
        let fb: [1]u32 = [0];
        const lines = _.findLinesNamed(axis, name, *fb);
        const oz: i16 = if (idx >= 0)
            _.nthLineForwards(axis, lines, 0, if (idx > 1) idx as i32 else 1)
        else
            _.nthLineBackwards(axis, lines, track_count as i16, -(idx as i32));
        return originZeroToGridLine(oz, track_count);
    }

    /// Resolve named lines and named spans for both `start` and `end` of a grid placement.
    // Resolve named lines and spans into numeric placements
    // Build the per-line name groups of the explicit grid in the passed axis as a
    // [`GridLineNames`], with `repeat()`s expanded. Only names given explicitly in the track
    // template are included; the implicit `<name>-start`/`<name>-end` names generated by
    // `grid-template-areas` are omitted (matching the resolved value of
    // `grid-template-rows`/`grid-template-columns` in browsers) but remain resolvable for
    // placement via [`GridLineNames::resolve_line_names`].
    //
    // Line indices are relative to the explicit grid (line 0 = start of the first explicit track).
    // The names of each explicit grid line in a single axis, stored in CSR (compressed sparse
    // row) format: a single flat `Vec` of names plus a `Vec` of offsets into it (one more offset
    // than there are lines). The names of line `i` (0-indexed) are `names[offsets[i]..offsets[i + 1]]`.
    //
    // Line indices here are relative to the explicit grid;
    // [`DetailedGridTracksInfo`](crate::DetailedGridTracksInfo) provides accessors with indices
    // relative to the full grid (including implicit tracks).
    //
    // Iterate over per-line name groups with [`GridLineNames::iter`], or access a single line's
    // names with [`GridLineNames::line`]. A grid with no named lines is represented by two empty
    // `Vec`s (see [`GridLineNames::is_empty`]).
    // The names of every grid line in the axis, concatenated in line order
    // Resolve named lines and spans using the retained line-name map and the passed grid area map
    // Iterate over the name group (`&[S]`) of each grid line in line order
    // Iterate over the name group (`&[S]`) of each grid line in line order, additionally
    // yielding `leading_empty` empty groups before the stored lines and `trailing_empty`
    // empty groups after them (representing unnamed implicit grid lines)
    // Iterator over the per-line name groups of a [`GridLineNames`]. Yields one `&[S]` per grid
    // line (which is empty for unnamed lines)
    pub fn resolveLineNames(axis: GridAreaAxis, pair: NamedLinePair): ResolvedLinePair {
        // Stable sort by line number preserves the source order of names within each line
        const track_count = _.explicitTrackCount(axis);

        let start_p = pair.start;
        if (start_p.kind == .NamedLine) {
            start_p = NamedGridPlacement.line(_.findNamedLine(axis, start_p.name, start_p.line_num, .Start));
        }

        let end_p = pair.end;
        if (end_p.kind == .NamedLine) {
            end_p = NamedGridPlacement.line(_.findNamedLine(axis, end_p.name, end_p.line_num, .End));
        }

        // Definite start line + NamedSpan end
        // Search forwards from the resolved start line to find the Nth line matching `end.name`.
        // Implicit lines beyond the explicit grid match every line name per CSS Grid L2 §8.3.
        if (start_p.kind == .Line && start_p.line_num != 0 && end_p.kind == .NamedSpan) {
            // Offsets into `names`: line `i`'s names are `names[offsets[i]..offsets[i + 1]]`.
            // Either empty (no named lines) or of length `line count + 1`.
            // The number of grid lines represented (zero if the grid has no named lines)
            const after_start: i16 = clampI16((gridLineToOriginZero(start_p.line_num, track_count) as i32) + 1);
            let fb: [1]u32 = [0];
            const lines = _.findLinesNamed(axis, end_p.name, *fb);
            const span_n: i32 = if (end_p.span_count > 1) end_p.span_count as i32 else 1;
            // If both the *-start and *-end values of its grid-placement properties specify a line, its grid span is implicit.
            // If it has an explicit span value, its grid span is explicit.
            // Otherwise, its grid span is automatic:
            //   - if it is subgridded in that axis, its grid span is determined from its <line-name-list>;
            //   - otherwise its grid span is 1.
            //
            // <https://drafts.csswg.org/css-grid-2/#grid-span>
            const end_oz = _.nthLineForwards(axis, lines, after_start, span_n);
            return ResolvedLinePair{
                start: ResolvedGridPlacement.line(start_p.line_num),
                end: ResolvedGridPlacement.line(originZeroToGridLine(end_oz, track_count)),
            };
        }

        // NamedSpan start + Definite end line
        // Search backwards from the resolved end line to find the Nth line matching `start.name`.
        // Implicit lines before the explicit grid match every line name per CSS Grid L2 §8.3.
        if (start_p.kind == .NamedSpan && end_p.kind == .Line && end_p.line_num != 0) {
            const before_end: i16 = clampI16((gridLineToOriginZero(end_p.line_num, track_count) as i32) - 1);
            let fb: [1]u32 = [0];
            const lines = _.findLinesNamed(axis, start_p.name, *fb);
            const span_n: i32 = if (start_p.span_count > 1) start_p.span_count as i32 else 1;
            const start_oz = _.nthLineBackwards(axis, lines, before_end, span_n);
            return ResolvedLinePair{
                start: ResolvedGridPlacement.line(originZeroToGridLine(start_oz, track_count)),
                end: ResolvedGridPlacement.line(end_p.line_num),
            };
        }

        const out_start = switch (start_p.kind) {
            .Auto => ResolvedGridPlacement.auto(),
            .Line => ResolvedGridPlacement.line(start_p.line_num),
            .Span => ResolvedGridPlacement.span(start_p.span_count),
            .NamedSpan => ResolvedGridPlacement.span(1),
            .NamedLine => ResolvedGridPlacement.auto(),
        };
        const out_end = switch (end_p.kind) {
            .Auto => ResolvedGridPlacement.auto(),
            .Line => ResolvedGridPlacement.line(end_p.line_num),
            .Span => ResolvedGridPlacement.span(end_p.span_count),
            .NamedSpan => ResolvedGridPlacement.span(1),
            .NamedLine => ResolvedGridPlacement.auto(),
        };
        return ResolvedLinePair{ start: out_start, end: out_end };
    }

    // Resolve named lines for both the `start` and `end` of a row-axis grid placement
    pub fn resolveRowNames(pair: NamedLinePair): ResolvedLinePair {
        return _.resolveLineNames(.Row, pair);
    }

    // Resolve named lines for both the `start` and `end` of a column-axis grid placement
    pub fn resolveColumnNames(pair: NamedLinePair): ResolvedLinePair {
        return _.resolveLineNames(.Column, pair);
    }
}

// ============================================================================
// CSS Grid Level 2 Subgrid Named Line Inheritance, Auto-Fill Repeat & Clamping
// ============================================================================

fn subgridIsSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn subgridTrim(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && subgridIsSpace(s[start])) : (start += 1) {}
    let end = s.len;
    while (end > start && subgridIsSpace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn subgridEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

fn subgridCollectBracketGroups(
    seg: []const u8,
    out: *ManagedVec<[]const u8>,
    max_groups: usize
) {
    let i: usize = 0;
    while (i < seg.len && out.items.len < max_groups) {
        while (i < seg.len && seg[i] != '[') : (i += 1) {}
        if (i >= seg.len) break;
        const start = i + 1;
        i += 1;
        while (i < seg.len && seg[i] != ']') : (i += 1) {}
        const inner = subgridTrim(seg[start..i]);
        out.push(inner) catch break;
        if (i < seg.len) i += 1;
    }
}

fn subgridPushTokens(
    out: *ManagedVec<NamedGridLine>,
    grp: []const u8,
    line_1based: u16
) {
    let i: usize = 0;
    while (i < grp.len) {
        while (i < grp.len && subgridIsSpace(grp[i])) : (i += 1) {}
        if (i >= grp.len) break;
        const start = i;
        while (i < grp.len && !subgridIsSpace(grp[i])) : (i += 1) {}
        out.push(NamedGridLine{
            name: grp[start..i],
            line: line_1based,
        }) catch break;
    }
}

/// Computes the automatic span of a subgrid axis when placement is `auto / auto` (CSS Grid L2 §2.1):
/// if the subgrid specifies explicit line-name slots without `auto-fill`, its automatic span is
/// `max(1, explicit_line_slots - 1)`.
pub fn subgridAutoSpanFromLineNames(raw: string, own_names: []const NamedGridLine): usize {
    let max_slots: usize = 0;
    if (raw.len > 0) {
        let slots: usize = 0;
        let i: usize = 0;
        while (i < raw.len) {
            while (i < raw.len && subgridIsSpace(raw[i])) : (i += 1) {}
            if (i >= raw.len) break;
            if (raw[i] == '[') {
                i += 1;
                while (i < raw.len && raw[i] != ']') : (i += 1) {}
                slots += 1;
                if (i < raw.len) i += 1;
            } else if (i + 7 <= raw.len && subgridEqlIgnoreCase(raw[i .. i + 7], "repeat(")) {
                const open_idx = i + 6;
                let depth_p: u32 = 1;
                let j = open_idx + 1;
                while (j < raw.len && depth_p > 0) : (j += 1) {
                    if (raw[j] == '(') depth_p += 1
                    else if (raw[j] == ')') depth_p -= 1;
                }
                const close_idx = if (depth_p == 0 && j > 0) j - 1 else raw.len;
                const args = raw[open_idx + 1 .. close_idx];
                if (comma_idx := std.mem.indexOfScalar(u8, args, ',')) {
                    const cnt_tok = subgridTrim(args[0..comma_idx]);
                    const body = subgridTrim(args[comma_idx + 1 ..]);
                    if (!subgridEqlIgnoreCase(cnt_tok, "auto-fill")) {
                        const rep_n = std.fmt.parseInt(usize, cnt_tok, 10) catch 0;
                        if (rep_n > 0) {
                            let pat_slots: usize = 0;
                            let bi: usize = 0;
                            while (bi < body.len) {
                                while (bi < body.len && body[bi] != '[') : (bi += 1) {}
                                if (bi >= body.len) break;
                                bi += 1;
                                while (bi < body.len && body[bi] != ']') : (bi += 1) {}
                                pat_slots += 1;
                                if (bi < body.len) bi += 1;
                            }
                            slots += rep_n * pat_slots;
                        }
                    }
                }
                i = if (close_idx < raw.len) close_idx + 1 else raw.len;
            } else {
                i += 1;
            }
        }
        if (slots > max_slots) max_slots = slots;
    }
    let k: usize = 0;
    while (k < own_names.len) : (k += 1) {
        const ln = own_names[k].line as usize;
        if (ln > max_slots) max_slots = ln;
    }
    if (max_slots >= 2) {
        return max_slots - 1;
    }
    return 1;
}

/// Merges parent grid named lines (and implicit `<area>-start`/`<area>-end` area edge lines, clamped across
/// subgrid boundaries) with a subgrid's own `<line-name-list>`, `repeat(auto-fill, <line-names>)`,
/// structured repeat names, and clamped subgrid `grid-template-areas` lines (CSS Grid Level 2 §2.3–2.4).
pub fn mergeSubgridNamedLines(
    alloc: std.mem.Allocator,
    parent_names: []const NamedGridLine,
    parent_areas: []const GridTemplateArea,
    is_col: bool,
    parent_start_0: usize,
    span: usize,
    flip_parent_axis: bool,
    subgrid_own_names: []const NamedGridLine,
    subgrid_raw_line_names: string,
    subgrid_repeat_names: []const NamedGridLine,
    subgrid_repeat_period: u16,
    subgrid_areas: []const GridTemplateArea
): ManagedVec<NamedGridLine> {
    let merged = ManagedVec<NamedGridLine>.init(alloc);
    const eff_span: usize = if (span > 0) span else 1;
    const total_lines: usize = eff_span + 1;
    const p_start_1: usize = parent_start_0 + 1;
    const p_end_1: usize = p_start_1 + eff_span;

    // 1. Inherit parent explicit named lines within [p_start_1 ..= p_end_1], plus cross-boundary -start/-end clamps.
    let pi: usize = 0;
    while (pi < parent_names.len) : (pi += 1) {
        const nl = parent_names[pi];
        const nl_line = nl.line as usize;
        if (nl_line >= p_start_1 && nl_line <= p_end_1) {
            const local_line: u16 = if (flip_parent_axis)
                ((p_end_1 - nl_line + 1) as u16)
            else
                ((nl_line - p_start_1 + 1) as u16);
            merged.push(NamedGridLine{ name: nl.name, line: local_line }) catch break;
        } else if (nl_line < p_start_1 && nl.name.len > 6 && std.mem.eql(u8, nl.name[nl.name.len - 6 ..], "-start")) {
            const base = nl.name[0 .. nl.name.len - 6];
            let has_cross_end = false;
            let pj: usize = 0;
            while (pj < parent_names.len) : (pj += 1) {
                const nl2 = parent_names[pj];
                if ((nl2.line as usize) > p_start_1
                    && nl2.name.len == base.len + 4
                    && std.mem.eql(u8, nl2.name[0..base.len], base)
                    && std.mem.eql(u8, nl2.name[base.len..], "-end"))
                {
                    has_cross_end = true;
                    break;
                }
            }
            if (has_cross_end) {
                const clamped_line: u16 = if (flip_parent_axis) (total_lines as u16) else 1;
                merged.push(NamedGridLine{ name: nl.name, line: clamped_line }) catch break;
            }
        } else if (nl_line > p_end_1 && nl.name.len > 4 && std.mem.eql(u8, nl.name[nl.name.len - 4 ..], "-end")) {
            const base = nl.name[0 .. nl.name.len - 4];
            let has_cross_start = false;
            let pj: usize = 0;
            while (pj < parent_names.len) : (pj += 1) {
                const nl2 = parent_names[pj];
                if ((nl2.line as usize) < p_end_1
                    && nl2.name.len == base.len + 6
                    && std.mem.eql(u8, nl2.name[0..base.len], base)
                    && std.mem.eql(u8, nl2.name[base.len..], "-start"))
                {
                    has_cross_start = true;
                    break;
                }
            }
            if (has_cross_start) {
                const clamped_line: u16 = if (flip_parent_axis) 1 else (total_lines as u16);
                merged.push(NamedGridLine{ name: nl.name, line: clamped_line }) catch break;
            }
        }
    }

    // 1b. Implicit `<area>-start` / `<area>-end` and bare `<area>` lines from `parent_areas`
    // are inherited per-axis in `mergeSubgridAreas` (with `column_start/end` and `row_start/end`
    // clamped independently to `1..=total_lines`, or `0` on non-overlapping axes) and resolved
    // zero-alloc by `resolveSubgridLine1Based`, `resolveSubgridNamedSpan1Based`,
    // `collectMatchingLineIndex`, and `findNamedAreaForAxis`.
    * = parent_areas;

    // 2. Parse subgrid raw `<line-name-list>` (including `repeat(N, ...)` and `repeat(auto-fill, ...)`).
    if (subgrid_raw_line_names.len > 0) {
        let before_groups = ManagedVec<[]const u8>.init(alloc);
        defer before_groups.deinit();
        let autofill_groups = ManagedVec<[]const u8>.init(alloc);
        defer autofill_groups.deinit();
        let after_groups = ManagedVec<[]const u8>.init(alloc);
        defer after_groups.deinit();
        let seen_autofill = false;

        let i: usize = 0;
        while (i < subgrid_raw_line_names.len) {
            while (i < subgrid_raw_line_names.len && subgridIsSpace(subgrid_raw_line_names[i])) : (i += 1) {}
            if (i >= subgrid_raw_line_names.len) break;
            if (subgrid_raw_line_names[i] == '[') {
                const start = i + 1;
                i += 1;
                while (i < subgrid_raw_line_names.len && subgrid_raw_line_names[i] != ']') : (i += 1) {}
                const inner = subgridTrim(subgrid_raw_line_names[start..i]);
                if (seen_autofill) {
                    if (after_groups.items.len < total_lines) {
                        after_groups.push(inner) catch break;
                    }
                } else {
                    if (before_groups.items.len < total_lines) {
                        before_groups.push(inner) catch break;
                    }
                }
                if (i < subgrid_raw_line_names.len) i += 1;
            } else if (i + 7 <= subgrid_raw_line_names.len
                && subgridEqlIgnoreCase(subgrid_raw_line_names[i .. i + 7], "repeat("))
            {
                const open_idx = i + 6;
                let depth_p: u32 = 1;
                let j = open_idx + 1;
                while (j < subgrid_raw_line_names.len && depth_p > 0) : (j += 1) {
                    if (subgrid_raw_line_names[j] == '(') depth_p += 1
                    else if (subgrid_raw_line_names[j] == ')') depth_p -= 1;
                }
                const close_idx = if (depth_p == 0 && j > 0) j - 1 else subgrid_raw_line_names.len;
                const args = subgrid_raw_line_names[open_idx + 1 .. close_idx];
                if (comma_idx := std.mem.indexOfScalar(u8, args, ',')) {
                    const cnt_tok = subgridTrim(args[0..comma_idx]);
                    const body = subgridTrim(args[comma_idx + 1 ..]);
                    if (subgridEqlIgnoreCase(cnt_tok, "auto-fill")) {
                        seen_autofill = true;
                        subgridCollectBracketGroups(body, &autofill_groups, total_lines);
                    } else {
                        const rep_n = std.fmt.parseInt(usize, cnt_tok, 10) catch 0;
                        if (rep_n > 0) {
                            let pat = ManagedVec<[]const u8>.init(alloc);
                            defer pat.deinit();
                            subgridCollectBracketGroups(body, &pat, total_lines);
                            if (pat.items.len > 0) {
                                let r: usize = 0;
                                while (r < rep_n) : (r += 1) {
                                    const cur_len = if (seen_autofill) after_groups.items.len else before_groups.items.len;
                                    if (cur_len >= total_lines) break;
                                    let pi2: usize = 0;
                                    while (pi2 < pat.items.len) : (pi2 += 1) {
                                        if (seen_autofill) {
                                            if (after_groups.items.len >= total_lines) break;
                                            after_groups.push(pat.items[pi2]) catch break;
                                        } else {
                                            if (before_groups.items.len >= total_lines) break;
                                            before_groups.push(pat.items[pi2]) catch break;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                i = if (close_idx < subgrid_raw_line_names.len) close_idx + 1 else subgrid_raw_line_names.len;
            } else {
                i += 1;
            }
        }

        const b_cnt = before_groups.items.len;
        const a_cnt = after_groups.items.len;
        const r_cnt = autofill_groups.items.len;
        const reps: usize = if (r_cnt > 0 && b_cnt + a_cnt < total_lines)
            (total_lines - b_cnt - a_cnt) / r_cnt
        else
            0;

        let line_1: usize = 1;
        let bi: usize = 0;
        while (bi < b_cnt && line_1 <= total_lines) : (bi += 1) {
            subgridPushTokens(&merged, before_groups.items[bi], line_1 as u16);
            line_1 += 1;
        }
        let rep_i: usize = 0;
        while (rep_i < reps && line_1 <= total_lines) : (rep_i += 1) {
            let ri: usize = 0;
            while (ri < r_cnt && line_1 <= total_lines) : (ri += 1) {
                subgridPushTokens(&merged, autofill_groups.items[ri], line_1 as u16);
                line_1 += 1;
            }
        }
        let aft_i: usize = 0;
        while (aft_i < a_cnt && line_1 <= total_lines) : (aft_i += 1) {
            subgridPushTokens(&merged, after_groups.items[aft_i], line_1 as u16);
            line_1 += 1;
        }
    }

    // 3. Merge structured subgrid own named lines (clamped to 1..=total_lines).
    let oi: usize = 0;
    while (oi < subgrid_own_names.len) : (oi += 1) {
        const nl = subgrid_own_names[oi];
        if (nl.line >= 1 && (nl.line as usize) <= total_lines) {
            merged.push(nl) catch break;
        }
    }

    // 4. Expand structured `repeat(auto-fill, <line-names>)` pattern across 1..=total_lines.
    if (subgrid_repeat_names.len > 0) {
        let period: usize = subgrid_repeat_period as usize;
        if (period == 0) {
            let max_slot: usize = 1;
            let ri: usize = 0;
            while (ri < subgrid_repeat_names.len) : (ri += 1) {
                const sl = subgrid_repeat_names[ri].line as usize;
                if (sl > max_slot) max_slot = sl;
            }
            period = max_slot;
        }
        if (period > 0) {
            const full_reps = total_lines / period;
            let rep: usize = 0;
            while (rep < full_reps) : (rep += 1) {
                let ri: usize = 0;
                while (ri < subgrid_repeat_names.len) : (ri += 1) {
                    const slot0: usize = if (subgrid_repeat_names[ri].line > 0) ((subgrid_repeat_names[ri].line as usize) - 1) else 0;
                    const line_1: usize = rep * period + slot0 + 1;
                    if (line_1 <= total_lines) {
                        merged.push(NamedGridLine{
                            name: subgrid_repeat_names[ri].name,
                            line: line_1 as u16,
                        }) catch break;
                    }
                }
            }
        }
    }

    * = subgrid_areas;

    // 5. Sort by ascending 1-based line index (fast-path when already sorted) and deduplicate `(name, line)`.
    if (merged.items.len > 1) {
        let already_sorted = true;
        let chk: usize = 1;
        while (chk < merged.items.len) : (chk += 1) {
            if (merged.items[chk - 1].line > merged.items[chk].line) {
                already_sorted = false;
                break;
            }
        }
        if (!already_sorted) {
            let si: usize = 1;
            while (si < merged.items.len) : (si += 1) {
                const key = merged.items[si];
                let sj = si;
                while (sj > 0 && merged.items[sj - 1].line > key.line) : (sj -= 1) {
                    merged.items[sj] = merged.items[sj - 1];
                }
                merged.items[sj] = key;
            }
        }
        // Deduplicate identical `(name, line)` entries within each same-line group in O(N).
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < merged.items.len) : (read_idx += 1) {
            const cur = merged.items[read_idx];
            let dup = false;
            let bk = write_idx;
            while (bk > 0 && merged.items[bk - 1].line == cur.line) {
                bk -= 1;
                if (std.mem.eql(u8, merged.items[bk].name, cur.name)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                merged.items[write_idx] = cur;
                write_idx += 1;
            }
        }
        merged.len = write_idx;
        merged.items = merged.items[0..write_idx];
    }

    return merged;
}

fn subgridMatchesWithSuffix(haystack: string, base: string, suffix: string): bool {
    if (haystack.len != base.len + suffix.len) return false;
    return std.mem.eql(u8, haystack[0..base.len], base) && std.mem.eql(u8, haystack[base.len..], suffix);
}

/// Resolves a named line in `[1..=max_line]` against merged named lines AND clamped areas
/// per CSS Grid §8.3 & L2 §2.3–2.4: for bare `<custom-ident>` (`value == 0 || value == 1`
/// without `-start`/`-end`), prioritizes `<ident>-start` (start) / `<ident>-end` (end) from
/// explicit named lines and clamped areas before falling back to literal `<ident>` lines.
pub fn resolveSubgridLine1Based(
    p: GridPlacement,
    max_line: i32,
    merged_names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): i32? {
    if (p.kind == .Line) {
        const v: i32 = p.value as i32;
        if (v > 0) return v;
        if (v < 0) return max_line + 1 + v;
        return null;
    }
    if (p.kind == .NamedLine) {
        const target_idx: i32 = if (p.value == 0) 1 else (p.value as i32);
        const suffix_edge = splitAreaEdgeName(p.name);

        // CSS Grid §8.3: bare `<custom-ident>` (no explicit count != 1, not already `-start`/`-end`)
        // resolves to the first `<ident>-start` (for start) or `<ident>-end` (for end) line if any exists
        // (from either explicit named lines or clamped grid-template-areas), before falling back to `[<ident>]`.
        if (suffix_edge == null && target_idx == 1) {
            const want_suffix: string = if (is_end) "-end" else "-start";
            let best_edge: i32? = null;
            let ei: usize = 0;
            while (ei < merged_names.len) : (ei += 1) {
                if (subgridMatchesWithSuffix(merged_names[ei].name, p.name, want_suffix)) {
                    const ln: i32 = merged_names[ei].line as i32;
                    if (be := best_edge) {
                        if (ln < be) best_edge = ln;
                    } else {
                        best_edge = ln;
                    }
                }
            }
            ei = 0;
            while (ei < areas.len) : (ei += 1) {
                const area = areas[ei];
                if (std.mem.eql(u8, area.name, p.name)) {
                    const raw_ln: i32 = if (is_col)
                        (if (is_end) (area.column_end as i32) else (area.column_start as i32))
                    else
                        (if (is_end) (area.row_end as i32) else (area.row_start as i32));
                    if (raw_ln >= 1) {
                        const cln = if (raw_ln > max_line) max_line else raw_ln;
                        if (be := best_edge) {
                            if (cln < be) best_edge = cln;
                        } else {
                            best_edge = cln;
                        }
                    }
                }
            }
            if (be := best_edge) {
                return be;
            }
        }

        let matches: [128]i32 = [0; 128];
        let m_len: usize = 0;
        let overflow_count: i32 = 0;

        // 1. Collect deduplicated matching explicit/inherited named lines (merged_names is sorted by line).
        let i: usize = 0;
        while (i < merged_names.len) : (i += 1) {
            if (std.mem.eql(u8, merged_names[i].name, p.name)) {
                const ln: i32 = merged_names[i].line as i32;
                let dup = false;
                let k: usize = 0;
                while (k < m_len) : (k += 1) {
                    if (matches[k] == ln) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    if (m_len < 128) {
                        matches[m_len] = ln;
                        m_len += 1;
                    } else {
                        overflow_count += 1;
                    }
                }
            }
        }

        // 2. Also collect matching implicit `<area>-start` / `<area>-end` lines from clamped areas.
        if (se := suffix_edge) {
            i = 0;
            while (i < areas.len) : (i += 1) {
                const area = areas[i];
                if (std.mem.eql(u8, area.name, se.area_name)) {
                    const raw_ln: i32 = if (is_col)
                        (if (se.end == .Start) (area.column_start as i32) else (area.column_end as i32))
                    else
                        (if (se.end == .Start) (area.row_start as i32) else (area.row_end as i32));
                    if (raw_ln >= 1) {
                        const aln = if (raw_ln > max_line) max_line else raw_ln;
                        let dup = false;
                        let k: usize = 0;
                        while (k < m_len) : (k += 1) {
                            if (matches[k] == aln) {
                                dup = true;
                                break;
                            }
                        }
                        if (!dup && m_len < 128) {
                            matches[m_len] = aln;
                            m_len += 1;
                        }
                    }
                }
            }
        }

        // Sort combined unique matches ascending.
        let si: usize = 1;
        while (si < m_len) : (si += 1) {
            const key = matches[si];
            let sj = si;
            while (sj > 0 && matches[sj - 1] > key) : (sj -= 1) {
                matches[sj] = matches[sj - 1];
            }
            matches[sj] = key;
        }

        const total_matches: i32 = (m_len as i32) + overflow_count;
        if (total_matches > 0) {
            if (target_idx > 0) {
                const idx = (target_idx - 1) as usize;
                if (idx < m_len) {
                    return matches[idx];
                }
                return max_line + (target_idx - total_matches);
            } else {
                const want = (-target_idx) as usize;
                if (want <= m_len) {
                    return matches[m_len - want];
                }
                return 1 - ((-target_idx) - total_matches);
            }
        }
        // Unknown line name: CSS Grid §8.3 counts implicit lines past boundary (will be clamped by subgrid).
        return if (target_idx > 0) (max_line + target_idx) else (1 + target_idx);
    }
    return null;
}

/// Resolves a `span N <name>` target 1-based line relative to `anchor_1based` in a subgrid axis
/// (deduplicating combined explicit named lines and clamped area edge lines).
pub fn resolveSubgridNamedSpan1Based(
    name: string,
    span_n_raw: i16,
    anchor_1based: i32,
    forward: bool,
    max_line: i32,
    merged_names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool
): i32 {
    const need: i32 = if (span_n_raw > 0) (span_n_raw as i32) else 1;
    let matches: [128]i32 = [0; 128];
    let m_len: usize = 0;

    let i: usize = 0;
    while (i < merged_names.len) : (i += 1) {
        if (std.mem.eql(u8, merged_names[i].name, name)) {
            const ln: i32 = merged_names[i].line as i32;
            const ok = if (forward) (ln > anchor_1based) else (ln < anchor_1based);
            if (!ok) continue;
            let dup = false;
            let k: usize = 0;
            while (k < m_len) : (k += 1) {
                if (matches[k] == ln) {
                    dup = true;
                    break;
                }
            }
            if (!dup && m_len < 128) {
                matches[m_len] = ln;
                m_len += 1;
            }
        }
    }

    if (se := splitAreaEdgeName(name)) {
        i = 0;
        while (i < areas.len) : (i += 1) {
            if (std.mem.eql(u8, areas[i].name, se.area_name)) {
                const raw_ln: i32 = if (is_col)
                    (if (se.end == .Start) (areas[i].column_start as i32) else (areas[i].column_end as i32))
                else
                    (if (se.end == .Start) (areas[i].row_start as i32) else (areas[i].row_end as i32));
                if (raw_ln >= 1) {
                    const cln = if (raw_ln > max_line) max_line else raw_ln;
                    const ok = if (forward) (cln > anchor_1based) else (cln < anchor_1based);
                    if (ok) {
                        let dup = false;
                        let k: usize = 0;
                        while (k < m_len) : (k += 1) {
                            if (matches[k] == cln) {
                                dup = true;
                                break;
                            }
                        }
                        if (!dup && m_len < 128) {
                            matches[m_len] = cln;
                            m_len += 1;
                        }
                    }
                }
            }
        }
    }

    let si: usize = 1;
    while (si < m_len) : (si += 1) {
        const key = matches[si];
        let sj = si;
        while (sj > 0 && matches[sj - 1] > key) : (sj -= 1) {
            matches[sj] = matches[sj - 1];
        }
        matches[sj] = key;
    }

    if (forward) {
        const idx = (need - 1) as usize;
        if (idx < m_len) return matches[idx];
        return max_line + (need - (m_len as i32));
    } else {
        const from_end = need as usize;
        if (from_end <= m_len) return matches[m_len - from_end];
        return 1 - (need - (m_len as i32));
    }
}

/// Clamps a child's `Line<GridPlacement>` on a subgridded axis strictly into `[1 ..= span + 1]`
/// per CSS Grid Level 2 §2.2 (subgrids never create implicit tracks on subgridded axes).
pub fn clampSubgridPlacementAxis(
    placement: Line<GridPlacement>,
    span: usize,
    merged_names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool
): Line<GridPlacement> {
    const sp_i32: i32 = if (span > 0) (span as i32) else 1;
    const max_line: i32 = sp_i32 + 1;
    const s_p = placement.start;
    const e_p = placement.end;
    const s_ln_opt = resolveSubgridLine1Based(s_p, max_line, merged_names, areas, is_col, false);
    const e_ln_opt = resolveSubgridLine1Based(e_p, max_line, merged_names, areas, is_col, true);

    if (s_ln := s_ln_opt) {
        if (e_ln := e_ln_opt) {
            let a = s_ln;
            let b = e_ln;
            if (a > b) {
                const tmp = a;
                a = b;
                b = tmp;
            }
            if (a < 1) a = 1;
            if (a > max_line) a = max_line;
            if (b < 1) b = 1;
            if (b > max_line) b = max_line;
            if (a == b) {
                if (a >= max_line) {
                    a = if (max_line > 1) (max_line - 1) else 1;
                    b = max_line;
                } else {
                    b = a + 1;
                }
            }
            return Line<GridPlacement>{
                start: GridPlacement.line(a as i16),
                end: GridPlacement.line(b as i16),
            };
        }
        if (e_p.kind == .Span || e_p.kind == .NamedSpan) {
            let target_b: i32 = 0;
            if (e_p.kind == .NamedSpan) {
                target_b = resolveSubgridNamedSpan1Based(e_p.name, e_p.value, s_ln, true, max_line, merged_names, areas, is_col);
            } else {
                let sp_cnt: i32 = if (e_p.value > 0) (e_p.value as i32) else 1;
                if (sp_cnt > sp_i32) sp_cnt = sp_i32;
                target_b = s_ln + sp_cnt;
            }
            let a = if (s_ln < 1) 1 else if (s_ln > max_line) max_line else s_ln;
            let b = if (target_b < 1) 1 else if (target_b > max_line) max_line else target_b;
            if (a >= max_line) {
                b = max_line;
                a = if (max_line > 1) (max_line - 1) else 1;
            } else if (b <= a) {
                b = if (a + 1 <= max_line) (a + 1) else max_line;
            }
            return Line<GridPlacement>{
                start: GridPlacement.line(a as i16),
                end: GridPlacement.line(b as i16),
            };
        }
        // Start line definite, End auto
        let a = s_ln;
        let b: i32 = 0;
        if (a >= max_line) {
            a = if (max_line > 1) (max_line - 1) else 1;
            b = max_line;
        } else if (a < 1) {
            a = 1;
            b = if (max_line >= 2) 2 else max_line;
        } else {
            b = if (a + 1 <= max_line) (a + 1) else max_line;
        }
        return Line<GridPlacement>{
            start: GridPlacement.line(a as i16),
            end: GridPlacement.line(b as i16),
        };
    }

    if (e_ln := e_ln_opt) {
        if (s_p.kind == .Span || s_p.kind == .NamedSpan) {
            let target_a: i32 = 0;
            if (s_p.kind == .NamedSpan) {
                target_a = resolveSubgridNamedSpan1Based(s_p.name, s_p.value, e_ln, false, max_line, merged_names, areas, is_col);
            } else {
                let sp_cnt: i32 = if (s_p.value > 0) (s_p.value as i32) else 1;
                if (sp_cnt > sp_i32) sp_cnt = sp_i32;
                target_a = e_ln - sp_cnt;
            }
            let b = if (e_ln < 1) 1 else if (e_ln > max_line) max_line else e_ln;
            let a = if (target_a < 1) 1 else if (target_a > max_line) max_line else target_a;
            if (b <= 1) {
                a = 1;
                b = if (max_line >= 2) 2 else max_line;
            } else if (a >= b) {
                a = if (b > 1) (b - 1) else 1;
            }
            return Line<GridPlacement>{
                start: GridPlacement.line(a as i16),
                end: GridPlacement.line(b as i16),
            };
        }
        let b = if (e_ln < 1) 1 else if (e_ln > max_line) max_line else e_ln;
        let a: i32 = 1;
        if (b <= 1) {
            a = 1;
            b = if (max_line >= 2) 2 else max_line;
        } else {
            a = b - 1;
        }
        return Line<GridPlacement>{
            start: GridPlacement.line(a as i16),
            end: GridPlacement.line(b as i16),
        };
    }

    // Both indefinite: clamp explicit span to `span`
    if (s_p.kind == .Span || s_p.kind == .NamedSpan) {
        let sp_cnt: i32 = if (s_p.value > 0) (s_p.value as i32) else 1;
        if (sp_cnt > sp_i32) sp_cnt = sp_i32;
        return Line<GridPlacement>{
            start: GridPlacement.span(sp_cnt as u16),
            end: GridPlacement.auto(),
        };
    }
    if (e_p.kind == .Span || e_p.kind == .NamedSpan) {
        let sp_cnt: i32 = if (e_p.value > 0) (e_p.value as i32) else 1;
        if (sp_cnt > sp_i32) sp_cnt = sp_i32;
        return Line<GridPlacement>{
            start: GridPlacement.span(sp_cnt as u16),
            end: GridPlacement.auto(),
        };
    }
    return placement;
}
