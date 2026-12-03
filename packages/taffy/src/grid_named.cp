// Source: 1:1 port from vendor/taffy/src/compute/grid/types/named.rs
// Pure CP resolver for CSS Grid named grid lines, `grid-template-areas`,
// `<custom-ident>` / `<integer> <custom-ident>` / `span <integer> <custom-ident>`,
// and `repeat()` named line expansion.
// Code for resolving name grid lines and areas

import { Line } from "./geometry.cp";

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
    positions: std.ArrayList(u32) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.positions.deinit(alloc);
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

fn sortAndDedupU32(list: *std.ArrayList(u32)) {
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
    list.items.len = write_idx;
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
    row_lines: std.ArrayList(NamedLineEntry) = .empty,
    // Map of column line names to line numbers. Each line name may correspond to multiple lines
    // so we store a `SmallVec`
    column_lines: std.ArrayList(NamedLineEntry) = .empty,
    // Map of area names to the lines of the area's edges
    // Whether the axis has any named lines at all
    areas: std.ArrayList(NamedAreaEntry) = .empty,
    // The (1-indexed line number, name) pairs of every column line named in the track template,
    // in source order (excludes the implicit names generated by `grid-template-areas`)
    column_line_name_pairs: std.ArrayList(LineNamePairRecord) = .empty,
    // The (1-indexed line number, name) pairs of every row line named in the track template,
    // in source order (excludes the implicit names generated by `grid-template-areas`)
    // Whether the current (last) line already contains the passed name
    row_line_name_pairs: std.ArrayList(LineNamePairRecord) = .empty,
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
        return NamedLineResolver{ alloc: alloc };
    }

    pub fn deinit(*_) {
        for (*e of _.row_lines.items) {
            e.deinit(_.alloc);
        }
        _.row_lines.deinit(_.alloc);
        for (*e of _.column_lines.items) {
            e.deinit(_.alloc);
        }
        _.column_lines.deinit(_.alloc);
        _.areas.deinit(_.alloc);
        _.column_line_name_pairs.deinit(_.alloc);
        _.row_line_name_pairs.deinit(_.alloc);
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
            _.areas.append(_.alloc, NamedAreaEntry{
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
                    _.areas.append(_.alloc, NamedAreaEntry{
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
            .Row => _.row_line_name_pairs.append(_.alloc, LineNamePairRecord{ line: line_1based, name: line_name })?,
            .Column => _.column_line_name_pairs.append(_.alloc, LineNamePairRecord{ line: line_1based, name: line_name })?,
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
                _.areas.append(_.alloc, NamedAreaEntry{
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
            target_list.items[idx].positions.append(_.alloc, line_1based)?;
        } else {
            let entry = NamedLineEntry{ name: line_name };
            if (area_line != 0 && area_line != line_1based) {
                entry.positions.append(_.alloc, area_line)?;
            }
            entry.positions.append(_.alloc, line_1based)?;
            target_list.append(_.alloc, entry)?;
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
