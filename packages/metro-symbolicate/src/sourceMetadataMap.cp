// metro-symbolicate/src/sourceMetadataMap.cp — x_facebook_sources function map decoder and consumer
const std = @import("std");
import {
    BasicSourceMap,
    FunctionMap,
    MixedSourceMap,
    SourceMapKind,
    normalizeSourcePath,
    SEMICOLON,
    COMMA,
    decodeVlqAt,
} from "../../metro-source-map/src/index.cp";

pub struct FunctionMappingEntry {
    pub line: i32,
    pub column: i32,
    pub name: []const u8,
}

/// Compare two `(line, column)` positions (1-based line, 0-based column).
pub fn compareFunctionPositions(a_line: i32, a_col: i32, b_line: i32, b_col: i32): i32 {
    if (a_line == b_line) {
        return a_col - b_col;
    }
    return a_line - b_line;
}

/// Binary search for the enclosing function mapping at `(target_line, target_col)`.
pub fn findEnclosingMapping(
    mappings: []const FunctionMappingEntry,
    target_line: i32,
    target_col: i32,
): FunctionMappingEntry? {
    if (mappings.len == 0) { return null; }
    let first: usize = 0;
    let count: usize = mappings.len;
    while (count > 0) {
        const step = count / 2;
        const it = first + step;
        if (compareFunctionPositions(target_line, target_col, mappings[it].line, mappings[it].column) >= 0) {
            first = it + 1;
            count = count - step - 1;
        } else {
            count = step;
        }
    }
    if (first == 0) { return null; }
    return mappings[first - 1];
}

/// Decode a Metro `x_facebook_sources` VLQ `FunctionMap` into sorted `FunctionMappingEntry` slices.
pub fn decodeFunctionMap(allocator: std.mem.Allocator, function_map: FunctionMap): ![]FunctionMappingEntry {
    let parsed = std.ArrayList(FunctionMappingEntry).empty;
    errdefer parsed.deinit(allocator);
    if (function_map.mappings.len == 0 || function_map.names.len == 0) {
        return try parsed.toOwnedSlice(allocator);
    }

    const raw = function_map.mappings;
    let line: i32 = 1;
    let name_idx: i32 = 0;
    let column: i32 = 0;
    let i: usize = 0;

    while (i < raw.len) {
        if (raw[i] == SEMICOLON) {
            column = 0;
            i += 1;
            continue;
        }
        if (raw[i] == COMMA) {
            i += 1;
            continue;
        }
        let fields: [3]i32 = .{ 0, 0, 0 };
        let fcount: usize = 0;
        while (i < raw.len && raw[i] != COMMA && raw[i] != SEMICOLON) {
            const vlq_res = try decodeVlqAt(raw, i);
            i = vlq_res.next_index;
            if (fcount < 3) {
                fields[fcount] = vlq_res.value;
            }
            fcount += 1;
        }
        if (fcount >= 2) {
            // Metro function map VLQ format: (colDelta, nameDelta, [lineDelta]) or (nameDelta, lineDelta, colDelta)
            // Support standard Metro SourceMetadataMapConsumer decoding: [columnDelta, nameDelta, lineDelta=0]
            column += fields[0];
            name_idx += fields[1];
            line += fields[2];
            if (name_idx >= 0 && @as(usize, @intCast(name_idx)) < function_map.names.len) {
                const nu: usize = @intCast(name_idx);
                try parsed.append(allocator, FunctionMappingEntry{
                    line: line,
                    column: column,
                    name: function_map.names[nu],
                });
            }
        }
    }
    return try parsed.toOwnedSlice(allocator);
}

/// Consumes `x_facebook_sources` metadata to resolve enclosing function names (`SourceMetadataMapConsumer`).
pub struct SourceMetadataMapConsumer {
    allocator: std.mem.Allocator,
    source_map: MixedSourceMap,
    metadata_by_source: std.StringHashMap(FunctionMap),
    decoded_cache: std.StringHashMap([]FunctionMappingEntry),
    owned_keys: std.ArrayList([]u8),
    owned_slices: std.ArrayList([]FunctionMappingEntry),
    built: bool,

    pub static fn init(allocator: std.mem.Allocator, source_map: MixedSourceMap): SourceMetadataMapConsumer {
        return SourceMetadataMapConsumer{
            allocator: allocator,
            source_map: source_map,
            metadata_by_source: std.StringHashMap(FunctionMap).init(allocator),
            decoded_cache: std.StringHashMap([]FunctionMappingEntry).init(allocator),
            owned_keys: std.ArrayList([]u8).empty,
            owned_slices: std.ArrayList([]FunctionMappingEntry).empty,
            built: false,
        };
    }

    pub fn deinit(*_) {
        _.metadata_by_source.deinit();
        _.decoded_cache.deinit();
        for (k of _.owned_keys.items) {
            unsafe { _.allocator.free(k); }
        }
        _.owned_keys.deinit(_.allocator);
        for (sl of _.owned_slices.items) {
            unsafe { _.allocator.free(sl); }
        }
        _.owned_slices.deinit(_.allocator);
    }

    fn ingestBasicMap(*_, map: BasicSourceMap): !void {
        const xfb = map.x_facebook_sources ?? return;
        let i: usize = 0;
        while (i < xfb.len && i < map.sources.len) {
            if (fmap := xfb[i]) {
                const norm = try normalizeSourcePath(_.allocator, map.sources[i], map.source_root);
                if (!_.metadata_by_source.contains(norm)) {
                    try _.owned_keys.append(_.allocator, norm);
                    try _.metadata_by_source.put(norm, fmap);
                } else {
                    unsafe { _.allocator.free(norm); }
                }
            }
            i += 1;
        }
    }

    fn ensureBuilt(*_): !void {
        if (_.built) { return; }
        if (_.source_map.kind == SourceMapKind.Basic) {
            try _.ingestBasicMap(_.source_map.basic.?);
        } else {
            const idx = _.source_map.indexed.?;
            for (sec of idx.sections) {
                try _.ingestBasicMap(sec.map);
            }
        }
        _.built = true;
    }

    fn getFunctionMappings(*_, source: []const u8): !([]const FunctionMappingEntry)? {
        try _.ensureBuilt();
        if (cached := _.decoded_cache.get(source)) {
            return cached;
        }
        const fmap = _.metadata_by_source.get(source) ?? return null;
        const decoded = try decodeFunctionMap(_.allocator, fmap);
        try _.owned_slices.append(_.allocator, decoded);
        try _.decoded_cache.put(source, decoded);
        return decoded;
    }

    /// Resolve the enclosing function name for `(source, line, column)`.
    pub fn functionNameFor(*_, source: ([]const u8)?, line: i32?, column: i32?): !([]const u8)? {
        if (source == null || line == null || column == null) {
            return null;
        }
        const mappings = (try _.getFunctionMappings(source.?)) ?? return null;
        if (entry := findEnclosingMapping(mappings, line.?, column.?)) {
            return entry.name;
        }
        return null;
    }

    /// Re-encode `x_facebook_sources` metadata aligned to a target `sources` slice.
    pub fn toArray(*_, allocator: std.mem.Allocator, sources: []const []const u8): ![]FunctionMap? {
        try _.ensureBuilt();
        let out = try unsafe { allocator.alloc(FunctionMap?, sources.len) };
        let i: usize = 0;
        while (i < sources.len) {
            out[i] = _.metadata_by_source.get(sources[i]);
            i += 1;
        }
        return out;
    }
}
