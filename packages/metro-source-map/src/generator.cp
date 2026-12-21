// metro-source-map/src/generator.cp — Generator, BundleBuilder, createIndexMap, and LineIndexedMappings
const std = @import("std");
import {
    SourceMapError,
    GeneratedOffset,
    FunctionMap,
    GeneratorFlags,
    ToMapOptions,
    BasicSourceMap,
    IndexMapSection,
    IndexSourceMap,
} from "./types.cp";
import { B64Builder, IndexedSet, SEMICOLON, COMMA, decodeVlqAt } from "./b64Builder.cp";

struct GeneratorLast {
    generated_column: i32 = 0,
    generated_line: i32 = 1,
    name: i32 = 0,
    source: i32 = 0,
    source_column: i32 = 0,
    source_line: i32 = 1,
}

/// Metro SourceMap v3 incremental generator (`Generator`).
pub struct Generator {
    allocator: std.mem.Allocator,
    builder: B64Builder,
    last: GeneratorLast,
    names: IndexedSet,
    source: i32,
    sources: std.ArrayList([]const u8),
    sources_content: std.ArrayList(([]const u8)?),
    x_facebook_sources: std.ArrayList(FunctionMap?),
    x_google_ignore_list: std.ArrayList(usize),

    pub static fn init(allocator: std.mem.Allocator): Generator {
        return Generator{
            allocator: allocator,
            builder: B64Builder.init(allocator),
            last: GeneratorLast{},
            names: IndexedSet.init(allocator),
            source: -1,
            sources: std.ArrayList([]const u8).empty,
            sources_content: std.ArrayList(([]const u8)?).empty,
            x_facebook_sources: std.ArrayList(FunctionMap?).empty,
            x_google_ignore_list: std.ArrayList(usize).empty,
        };
    }

    pub fn deinit(*_) {
        _.builder.deinit();
        _.names.deinit();
        _.sources.deinit(_.allocator);
        _.sources_content.deinit(_.allocator);
        _.x_facebook_sources.deinit(_.allocator);
        _.x_google_ignore_list.deinit(_.allocator);
    }

    pub fn startFile(*_, file: []const u8, code: ([]const u8)?, function_map: FunctionMap?, flags: GeneratorFlags): !void {
        const source_index = _.sources.items.len;
        try _.sources.append(_.allocator, file);
        _.source = @intCast(source_index);
        try _.sources_content.append(_.allocator, code);
        try _.x_facebook_sources.append(_.allocator, function_map);
        if (flags.add_to_ignore_list) {
            try _.x_google_ignore_list.append(_.allocator, source_index);
        }
    }

    pub fn endFile(*_) {
        _.source = -1;
    }

    pub fn addSimpleMapping(*_, generated_line: i32, generated_column: i32): !void {
        if (_.source == -1) {
            return SourceMapError.NoFileStarted;
        }
        if ((generated_line == _.last.generated_line && generated_column < _.last.generated_column) ||
            generated_line < _.last.generated_line) {
            return SourceMapError.NonMonotonicMapping;
        }
        if (generated_line > _.last.generated_line) {
            try _.builder.markLines(@intCast(generated_line - _.last.generated_line));
            _.last.generated_line = generated_line;
            _.last.generated_column = 0;
        }
        try _.builder.startSegment(generated_column - _.last.generated_column);
        _.last.generated_column = generated_column;
    }

    pub fn addSourceMapping(*_, generated_line: i32, generated_column: i32, source_line: i32, source_column: i32): !void {
        try _.addSimpleMapping(generated_line, generated_column);
        try _.builder.append(_.source - _.last.source);
        try _.builder.append(source_line - _.last.source_line);
        try _.builder.append(source_column - _.last.source_column);
        _.last.source = _.source;
        _.last.source_line = source_line;
        _.last.source_column = source_column;
    }

    pub fn addNamedSourceMapping(*_, generated_line: i32, generated_column: i32, source_line: i32, source_column: i32, name: []const u8): !void {
        try _.addSourceMapping(generated_line, generated_column, source_line, source_column);
        const name_idx: i32 = @intCast(try _.names.indexFor(name));
        try _.builder.append(name_idx - _.last.name);
        _.last.name = name_idx;
    }

    pub fn hasSourcesMetadata(): bool {
        for (meta of _.x_facebook_sources.items) {
            if (meta != null) { return true; }
        }
        return false;
    }

    pub fn toMap(allocator: std.mem.Allocator, file: ([]const u8)?, options: ToMapOptions): !BasicSourceMap {
        const sources_copy = try unsafe { allocator.dupe([]const u8, _.sources.items) };
        const names_copy = try unsafe { allocator.dupe([]const u8, _.names.items()) };
        const mappings_copy = try _.builder.toString(allocator);
        const sc: ([]const ([]const u8)?)? = if (options.exclude_source) null else try unsafe { allocator.dupe(([]const u8)?, _.sources_content.items) };
        const xfb: ([]const FunctionMap?)? = if (_.hasSourcesMetadata()) try unsafe { allocator.dupe(FunctionMap?, _.x_facebook_sources.items) } else null;
        const xig: ([]const usize)? = if (_.x_google_ignore_list.items.len > 0) try unsafe { allocator.dupe(usize, _.x_google_ignore_list.items) } else null;
        return BasicSourceMap{
            version: 3,
            file: file,
            sources: sources_copy,
            sources_content: sc,
            names: names_copy,
            mappings: mappings_copy,
            x_facebook_sources: xfb,
            x_google_ignore_list: xig,
        };
    }

    pub fn toString(allocator: std.mem.Allocator, file: ([]const u8)?, options: ToMapOptions): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"version\":3,");
        if (f := file) {
            try out.appendSlice(allocator, "\"file\":");
            try appendJsonString(allocator, &out, f);
            try out.append(allocator, ',');
        }
        try out.appendSlice(allocator, "\"sources\":[");
        let i: usize = 0;
        while (i < _.sources.items.len) {
            if (i > 0) { try out.append(allocator, ','); }
            try appendJsonString(allocator, &out, _.sources.items[i]);
            i += 1;
        }
        try out.appendSlice(allocator, "],");
        if (!options.exclude_source) {
            try out.appendSlice(allocator, "\"sourcesContent\":[");
            i = 0;
            while (i < _.sources_content.items.len) {
                if (i > 0) { try out.append(allocator, ','); }
                if (sc := _.sources_content.items[i]) {
                    try appendJsonString(allocator, &out, sc);
                } else {
                    try out.appendSlice(allocator, "null");
                }
                i += 1;
            }
            try out.appendSlice(allocator, "],");
        }
        if (_.x_google_ignore_list.items.len > 0) {
            try out.appendSlice(allocator, "\"x_google_ignoreList\":[");
            i = 0;
            while (i < _.x_google_ignore_list.items.len) {
                if (i > 0) { try out.append(allocator, ','); }
                const num = try std.fmt.allocPrint(allocator, "{d}", .{_.x_google_ignore_list.items[i]});
                defer { unsafe { allocator.free(num); } }
                try out.appendSlice(allocator, num);
                i += 1;
            }
            try out.appendSlice(allocator, "],");
        }
        try out.appendSlice(allocator, "\"names\":[");
        const nitems = _.names.items();
        i = 0;
        while (i < nitems.len) {
            if (i > 0) { try out.append(allocator, ','); }
            try appendJsonString(allocator, &out, nitems[i]);
            i += 1;
        }
        try out.appendSlice(allocator, "],\"mappings\":\"");
        try out.appendSlice(allocator, _.builder.asSlice());
        try out.appendSlice(allocator, "\"}");
        return try out.toOwnedSlice(allocator);
    }
}

pub fn appendJsonString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else {
            try out.append(allocator, ch);
        }
    }
    try out.append(allocator, '"');
}

pub const EMPTY_MAP: BasicSourceMap = BasicSourceMap{
    version: 3,
    sources: &.{},
    names: &.{},
    mappings: "A",
};

pub struct StringMeasure {
    pub line_breaks: i32,
    pub last_line_columns: i32,
}

/// Measure line breaks (`\r\n`, `\r`, `\n`) and trailing column count of a code chunk.
pub fn measureString(str: []const u8): StringMeasure {
    let line_breaks: i32 = 0;
    let last_line_start: usize = 0;
    let i: usize = 0;
    while (i < str.len) {
        if (str[i] == '\r') {
            line_breaks += 1;
            if (i + 1 < str.len && str[i + 1] == '\n') { i += 2; } else { i += 1; }
            last_line_start = i;
        } else if (str[i] == '\n') {
            line_breaks += 1;
            i += 1;
            last_line_start = i;
        } else {
            i += 1;
        }
    }
    return StringMeasure{
        line_breaks: line_breaks,
        last_line_columns: @intCast(str.len - last_line_start),
    };
}

pub fn createIndexMap(file: ([]const u8)?, sections: []const IndexMapSection): IndexSourceMap {
    return IndexSourceMap{ version: 3, file: file, sections: sections };
}

/// Concatenates code chunks and source maps into an indexed bundle source map (`BundleBuilder`).
pub struct BundleBuilder {
    allocator: std.mem.Allocator,
    file: ([]const u8)?,
    sections: std.ArrayList(IndexMapSection),
    line: i32,
    column: i32,
    code: std.ArrayList(u8),
    after_mapped_content: bool,

    pub static fn init(allocator: std.mem.Allocator, file: ([]const u8)?): BundleBuilder {
        return BundleBuilder{
            allocator: allocator,
            file: file,
            sections: std.ArrayList(IndexMapSection).empty,
            line: 0,
            column: 0,
            code: std.ArrayList(u8).empty,
            after_mapped_content: false,
        };
    }

    pub fn deinit(*_) {
        _.sections.deinit(_.allocator);
        _.code.deinit(_.allocator);
    }

    fn pushMapSection(*_, map: BasicSourceMap): !void {
        try _.sections.append(_.allocator, IndexMapSection{
            offset: GeneratedOffset{ lines: _.line, columns: _.column },
            map: map,
        });
    }

    fn endMappedContent(*_): !void {
        if (_.after_mapped_content) {
            try _.pushMapSection(EMPTY_MAP);
            _.after_mapped_content = false;
        }
    }

    pub fn append(*_, code: []const u8, map: BasicSourceMap?): !void {
        if (code.len == 0) { return; }
        const m = measureString(code);
        if (sm := map) {
            try _.pushMapSection(sm);
            _.after_mapped_content = true;
        } else {
            try _.endMappedContent();
            _.after_mapped_content = false;
        }
        _.line += m.line_breaks;
        if (m.line_breaks > 0) {
            _.column = m.last_line_columns;
        } else {
            _.column += m.last_line_columns;
        }
        try _.code.appendSlice(_.allocator, code);
    }

    pub fn getMap(*_, allocator: std.mem.Allocator): !IndexSourceMap {
        try _.endMappedContent();
        const secs = try unsafe { allocator.dupe(IndexMapSection, _.sections.items) };
        return createIndexMap(_.file, secs);
    }

    pub fn getCode(): []const u8 {
        return _.code.items;
    }
}

pub struct LineIndexedPosition {
    pub line1_based: i32,
    pub column0_based: i32,
}

fn isFieldAhead(mappings: []const u8, idx: usize): bool {
    return idx < mappings.len && mappings[idx] != SEMICOLON && mappings[idx] != COMMA;
}

/// Fast line-indexed VLQ lookup table (`LineIndexedMappings`) without decoding every segment upfront.
pub struct LineIndexedMappings {
    allocator: std.mem.Allocator,
    mappings: []const u8,
    line_byte_offset: []usize,
    src_line_at_start: []i32,
    src_col_at_start: []i32,
    line_count: usize,

    pub static fn init(allocator: std.mem.Allocator, mappings: []const u8): !LineIndexedMappings {
        let line_count: usize = 1;
        for (ch of mappings) {
            if (ch == SEMICOLON) { line_count += 1; }
        }
        let offsets = try unsafe { allocator.alloc(usize, line_count) };
        errdefer { unsafe { allocator.free(offsets); } }
        let src_lines = try unsafe { allocator.alloc(i32, line_count) };
        errdefer { unsafe { allocator.free(src_lines); } }
        let src_cols = try unsafe { allocator.alloc(i32, line_count) };
        errdefer { unsafe { allocator.free(src_cols); } }

        let orig_line: i32 = 1;
        let orig_col: i32 = 0;
        let line_idx: usize = 0;
        let cur: usize = 0;
        offsets[0] = 0;
        src_lines[0] = orig_line;
        src_cols[0] = orig_col;

        while (cur < mappings.len) {
            const c = mappings[cur];
            if (c == SEMICOLON) {
                cur += 1;
                line_idx += 1;
                offsets[line_idx] = cur;
                src_lines[line_idx] = orig_line;
                src_cols[line_idx] = orig_col;
                continue;
            }
            if (c == COMMA) {
                cur += 1;
                continue;
            }
            const r0 = try decodeVlqAt(mappings, cur);
            cur = r0.next_index;
            if (isFieldAhead(mappings, cur)) {
                const r1 = try decodeVlqAt(mappings, cur);
                cur = r1.next_index;
                const r2 = try decodeVlqAt(mappings, cur);
                cur = r2.next_index;
                orig_line += r2.value;
                const r3 = try decodeVlqAt(mappings, cur);
                cur = r3.next_index;
                orig_col += r3.value;
                if (isFieldAhead(mappings, cur)) {
                    const r4 = try decodeVlqAt(mappings, cur);
                    cur = r4.next_index;
                }
            }
        }
        return LineIndexedMappings{
            allocator: allocator,
            mappings: mappings,
            line_byte_offset: offsets,
            src_line_at_start: src_lines,
            src_col_at_start: src_cols,
            line_count: line_count,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.line_byte_offset); }
        unsafe { _.allocator.free(_.src_line_at_start); }
        unsafe { _.allocator.free(_.src_col_at_start); }
    }

    pub fn originalPositionFor(generated_line1: i32, generated_col0: i32): !LineIndexedPosition? {
        if (generated_line1 < 1 || @as(usize, @intCast(generated_line1)) > _.line_count) {
            return null;
        }
        const line_idx: usize = @intCast(generated_line1 - 1);
        let cur = _.line_byte_offset[line_idx];
        let orig_line = _.src_line_at_start[line_idx];
        let orig_col = _.src_col_at_start[line_idx];
        let gen_col: i32 = 0;
        let found = false;
        let found_has_source = false;
        let found_line: i32 = 0;
        let found_col: i32 = 0;

        while (cur < _.mappings.len) {
            const c = _.mappings[cur];
            if (c == SEMICOLON) { break; }
            if (c == COMMA) { cur += 1; continue; }
            const r0 = try decodeVlqAt(_.mappings, cur);
            cur = r0.next_index;
            gen_col += r0.value;
            if (gen_col > generated_col0) { break; }
            if (isFieldAhead(_.mappings, cur)) {
                const r1 = try decodeVlqAt(_.mappings, cur);
                cur = r1.next_index;
                const r2 = try decodeVlqAt(_.mappings, cur);
                cur = r2.next_index;
                orig_line += r2.value;
                const r3 = try decodeVlqAt(_.mappings, cur);
                cur = r3.next_index;
                orig_col += r3.value;
                if (isFieldAhead(_.mappings, cur)) {
                    const r4 = try decodeVlqAt(_.mappings, cur);
                    cur = r4.next_index;
                }
                found = true;
                found_has_source = true;
                found_line = orig_line;
                found_col = orig_col;
            } else {
                found = true;
                found_has_source = false;
            }
        }
        if (!found || !found_has_source) { return null; }
        return LineIndexedPosition{ line1_based: found_line, column0_based: found_col };
    }
}
