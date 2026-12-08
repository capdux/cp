// metro-source-map/src/types.cp — Core SourceMap v3 types, position math, path normalization, and binary search
const std = @import("std");
import { strEq } from "cap:ascii";

pub err SourceMapError {
    InvalidMapping,
    InvalidVlq,
    NoFileStarted,
    NonMonotonicMapping,
    EmptyComposeInput,
    UnimplementedLookupBias,
    InvalidJson,
    OutOfMemory,
}

pub enum LookupBias {
    GreatestLowerBound = 1,
    LeastUpperBound = 2,
}

pub const GREATEST_LOWER_BOUND: LookupBias = LookupBias.GreatestLowerBound;
pub const LEAST_UPPER_BOUND: LookupBias = LookupBias.LeastUpperBound;

pub fn lookupBiasToString(bias: LookupBias): []const u8 {
    return match (bias) {
        .GreatestLowerBound => "GREATEST_LOWER_BOUND",
        .LeastUpperBound => "LEAST_UPPER_BOUND",
    };
}

pub const FIRST_LINE: i32 = 1;
pub const FIRST_COLUMN: i32 = 0;

pub struct GeneratedPosition {
    pub line: i32?,
    pub column: i32?,
    pub bias: LookupBias? = null,
}

pub struct OriginalPosition {
    pub source: ([]const u8)? = null,
    pub name: ([]const u8)? = null,
    pub line: i32? = null,
    pub column: i32? = null,

    pub fn isEmpty(): bool {
        return _.source == null && _.line == null && _.column == null && _.name == null;
    }
}

pub const EMPTY_POSITION: OriginalPosition = OriginalPosition{
    source: null,
    name: null,
    line: null,
    column: null,
};

pub struct GeneratedOffset {
    pub lines: i32 = 0,
    pub columns: i32 = 0,
}

pub struct Mapping {
    pub generated_line: i32,
    pub generated_column: i32,
    pub source: ([]const u8)? = null,
    pub name: ([]const u8)? = null,
    pub original_line: i32? = null,
    pub original_column: i32? = null,
}

pub struct FunctionMap {
    pub names: []const []const u8 = &.{},
    pub mappings: []const u8 = "",
}

pub struct GeneratorFlags {
    pub add_to_ignore_list: bool = false,
}

pub struct ToMapOptions {
    pub exclude_source: bool = false,
}

pub struct BasicSourceMap {
    pub version: u8 = 3,
    pub file: ([]const u8)? = null,
    pub source_root: ([]const u8)? = null,
    pub sources: []const []const u8 = &.{},
    pub sources_content: ([]const ([]const u8)?)? = null,
    pub names: []const []const u8 = &.{},
    pub mappings: []const u8 = "",
    pub x_facebook_sources: ([]const FunctionMap?)? = null,
    pub x_google_ignore_list: ([]const usize)? = null,
}

pub struct IndexMapSection {
    pub offset: GeneratedOffset,
    pub map: BasicSourceMap,
}

pub struct IndexSourceMap {
    pub version: u8 = 3,
    pub file: ([]const u8)? = null,
    pub sections: []const IndexMapSection = &.{},
}

pub enum SourceMapKind {
    Basic,
    Indexed,
}

pub struct MixedSourceMap {
    pub kind: SourceMapKind,
    pub basic: BasicSourceMap? = null,
    pub indexed: IndexSourceMap? = null,

    pub static fn fromBasic(map: BasicSourceMap): MixedSourceMap {
        return MixedSourceMap{ kind: SourceMapKind.Basic, basic: map, indexed: null };
    }

    pub static fn fromIndexed(map: IndexSourceMap): MixedSourceMap {
        return MixedSourceMap{ kind: SourceMapKind.Indexed, basic: null, indexed: map };
    }
}

pub struct RawMappingTuple {
    pub generated_line: i32,
    pub generated_column: i32,
    pub source_line: i32? = null,
    pub source_column: i32? = null,
    pub name: ([]const u8)? = null,

    pub static fn simple(gen_line: i32, gen_col: i32): RawMappingTuple {
        return RawMappingTuple{ generated_line: gen_line, generated_column: gen_col };
    }

    pub static fn source(gen_line: i32, gen_col: i32, src_line: i32, src_col: i32): RawMappingTuple {
        return RawMappingTuple{
            generated_line: gen_line,
            generated_column: gen_col,
            source_line: src_line,
            source_column: src_col,
        };
    }

    pub static fn named(gen_line: i32, gen_col: i32, src_line: i32, src_col: i32, name: []const u8): RawMappingTuple {
        return RawMappingTuple{
            generated_line: gen_line,
            generated_column: gen_col,
            source_line: src_line,
            source_column: src_col,
            name: name,
        };
    }
}

pub struct ModuleSourceInput {
    pub path: []const u8,
    pub code: []const u8,
    pub map: []const RawMappingTuple = &.{},
    pub function_map: FunctionMap? = null,
    pub is_ignored: bool = false,
}

/// Subtract a section's `(lines, columns)` offset from a 1-based line / 0-based column position.
pub fn subtractOffsetFromPosition(pos: GeneratedPosition, offset: GeneratedOffset): GeneratedPosition {
    if (pos.line == null || pos.column == null) {
        return pos;
    }
    const line = pos.line.?;
    const col = pos.column.?;
    const new_line = line - offset.lines;
    const new_col = if (new_line == FIRST_LINE) col - offset.columns else col;
    return GeneratedPosition{
        line: new_line,
        column: new_col,
        bias: pos.bias,
    };
}

/// Add a section's `(lines, columns)` offset to a 1-based line / 0-based column position.
pub fn addOffsetToPosition(pos: GeneratedPosition, offset: GeneratedOffset): GeneratedPosition {
    if (pos.line == null || pos.column == null) {
        return pos;
    }
    const line = pos.line.?;
    const col = pos.column.?;
    const new_line = line + offset.lines;
    const new_col = if (line == FIRST_LINE) col + offset.columns else col;
    return GeneratedPosition{
        line: new_line,
        column: new_col,
        bias: pos.bias,
    };
}

/// Normalize a source path against an optional `sourceRoot`, resolving `.` and `..` segments.
pub fn normalizeSourcePath(allocator: std.mem.Allocator, source_input: []const u8, source_root: ([]const u8)?): ![]u8 {
    let combined: []u8 = undefined;
    if (root := source_root) {
        if (root.len > 0 && !std.mem.startsWith(u8, source_input, "/") &&
            std.mem.indexOf(u8, source_input, "://") == null) {
            if (root[root.len - 1] == '/') {
                combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ root, source_input });
            } else {
                combined = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ root, source_input });
            }
        } else {
            combined = try allocator.dupe(u8, source_input);
        }
    } else {
        combined = try allocator.dupe(u8, source_input);
    }
    defer allocator.free(combined);

    // Strip leading "./" when not absolute
    let work: []const u8 = combined;
    while (std.mem.startsWith(u8, work, "./")) {
        work = work[2..];
    }

    const is_abs = work.len > 0 && work[0] == '/';
    let parts = std.ArrayList([]const u8).empty;
    defer parts.deinit(allocator);

    let i: usize = 0;
    while (i < work.len) {
        while (i < work.len && work[i] == '/') { i += 1; }
        const start = i;
        while (i < work.len && work[i] != '/') { i += 1; }
        if (i == start) { break; }
        const seg = work[start..i];
        if (strEq(seg, ".")) {
            continue;
        } else if (strEq(seg, "..")) {
            if (parts.items.len > 0 && !strEq(parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                try parts.append(allocator, seg);
            }
        } else {
            try parts.append(allocator, seg);
        }
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    if (is_abs) {
        try out.append(allocator, '/');
    }
    let k: usize = 0;
    while (k < parts.items.len) {
        if (k > 0) { try out.append(allocator, '/'); }
        try out.appendSlice(allocator, parts.items[k]);
        k += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '.');
    }
    return try out.toOwnedSlice(allocator);
}

/// Compare two nullable strings lexicographically (null sorts before non-null).
pub fn compareNullableStrings(a: ([]const u8)?, b: ([]const u8)?): i32 {
    if (a == null && b == null) { return 0; }
    if (a == null) { return -1; }
    if (b == null) { return 1; }
    return match (std.mem.order(u8, a.?, b.?)) {
        .lt => -1,
        .eq => 0,
        .gt => 1,
    };
}

/// Binary search for the greatest index `i` where `offsets[i] <= target_pos` (0-based line, 0-based col).
pub fn greatestLowerBoundSection(offsets: []const GeneratedOffset, line0: i32, col0: i32): usize? {
    if (offsets.len == 0) { return null; }
    let first: usize = 0;
    let count: usize = offsets.len;
    while (count > 0) {
        const half = count / 2;
        const mid = first + half;
        const off = offsets[mid];
        const cmp: i32 = if (line0 == off.lines) col0 - off.columns else line0 - off.lines;
        if (cmp >= 0) {
            first = mid + 1;
            count = count - half - 1;
        } else {
            count = half;
        }
    }
    if (first == 0) { return null; }
    return first - 1;
}
