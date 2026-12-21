// metro-source-map/src/sourceMap.cp — fromRawMappings, fromRawMappingsIndexed, VLQ tuple conversion, and generateFunctionMap
const std = @import("std");
import { isAlpha, isAlnum } from "cap:ascii";
import {
    SourceMapError,
    GeneratedOffset,
    FunctionMap,
    GeneratorFlags,
    ToMapOptions,
    BasicSourceMap,
    IndexMapSection,
    IndexSourceMap,
    RawMappingTuple,
    ModuleSourceInput,
} from "./types.cp";
import { B64Builder, IndexedSet, SEMICOLON, COMMA, decodeVlqAt } from "./b64Builder.cp";
import { Generator, createIndexMap, appendJsonString } from "./generator.cp";

/// Count newline-delimited lines in `code` (matching Metro `countLines`).
pub fn countLines(code: []const u8): i32 {
    if (code.len == 0) { return 0; }
    let lines: i32 = 1;
    let i: usize = 0;
    while (i < code.len) {
        if (code[i] == '\r') {
            lines += 1;
            if (i + 1 < code.len && code[i + 1] == '\n') { i += 2; } else { i += 1; }
        } else if (code[i] == '\n') {
            lines += 1;
            i += 1;
        } else {
            i += 1;
        }
    }
    return lines;
}

/// Add a module's raw mapping tuples into a `Generator` with `carry_over` line offset.
pub fn addMappingsForFile(
    generator: *Generator,
    mappings: []const RawMappingTuple,
    module: ModuleSourceInput,
    carry_over: i32,
): !void {
    try generator.startFile(
        module.path,
        module.code,
        module.function_map,
        GeneratorFlags{ add_to_ignore_list: module.is_ignored },
    );
    for (m of mappings) {
        const gen_line = m.generated_line + carry_over;
        if (m.source_line != null && m.source_column != null) {
            if (nm := m.name) {
                try generator.addNamedSourceMapping(gen_line, m.generated_column, m.source_line.?, m.source_column.?, nm);
            } else {
                try generator.addSourceMapping(gen_line, m.generated_column, m.source_line.?, m.source_column.?);
            }
        } else {
            try generator.addSimpleMapping(gen_line, m.generated_column);
        }
    }
    generator.endFile();
}

/// Build a single `Generator` from a list of Metro modules and their raw mappings (`fromRawMappings`).
pub fn fromRawMappings(
    allocator: std.mem.Allocator,
    modules: []const ModuleSourceInput,
    offset_lines: i32,
): !Generator {
    let generator = Generator.init(allocator);
    errdefer generator.deinit();
    let carry_over = offset_lines;
    for (mod of modules) {
        if (mod.map.len > 0) {
            try addMappingsForFile(&generator, mod.map, mod, carry_over);
        }
        carry_over += countLines(mod.code);
    }
    return generator;
}

/// Build an indexed SourceMap with one section per module (`fromRawMappingsIndexed`).
pub fn fromRawMappingsIndexed(
    allocator: std.mem.Allocator,
    modules: []const ModuleSourceInput,
    offset_lines: i32,
    file: ([]const u8)?,
    options: ToMapOptions,
): !IndexSourceMap {
    let sections = std.ArrayList(IndexMapSection).empty;
    errdefer sections.deinit(allocator);
    let carry_over = offset_lines;
    for (mod of modules) {
        if (mod.map.len > 0) {
            let gen = Generator.init(allocator);
            defer gen.deinit();
            try addMappingsForFile(&gen, mod.map, mod, 0);
            const basic = try gen.toMap(allocator, null, options);
            try sections.append(allocator, IndexMapSection{
                offset: GeneratedOffset{ lines: carry_over, columns: 0 },
                map: basic,
            });
        }
        carry_over += countLines(mod.code);
    }
    return createIndexMap(file, try sections.toOwnedSlice(allocator));
}

/// Encode raw mapping tuples into a single-file VLQ `mappings` string (`vlqMapFromTuples`).
pub fn vlqMapFromTuples(
    allocator: std.mem.Allocator,
    tuples: []const RawMappingTuple,
    file_path: []const u8,
    code: ([]const u8)?,
): !BasicSourceMap {
    let gen = Generator.init(allocator);
    defer gen.deinit();
    try gen.startFile(file_path, code, null, GeneratorFlags{});
    for (t of tuples) {
        if (t.source_line != null && t.source_column != null) {
            if (nm := t.name) {
                try gen.addNamedSourceMapping(t.generated_line, t.generated_column, t.source_line.?, t.source_column.?, nm);
            } else {
                try gen.addSourceMapping(t.generated_line, t.generated_column, t.source_line.?, t.source_column.?);
            }
        } else {
            try gen.addSimpleMapping(t.generated_line, t.generated_column);
        }
    }
    gen.endFile();
    return try gen.toMap(allocator, null, ToMapOptions{});
}

/// Decode a VLQ `BasicSourceMap` back into `RawMappingTuple` entries (`decodeVlqMap`).
pub fn decodeVlqMap(allocator: std.mem.Allocator, map: BasicSourceMap): ![]RawMappingTuple {
    let out = std.ArrayList(RawMappingTuple).empty;
    errdefer out.deinit(allocator);

    let gen_line: i32 = 1;
    let gen_col: i32 = 0;
    let orig_line: i32 = 1;
    let orig_col: i32 = 0;
    let name_idx: i32 = 0;
    let i: usize = 0;
    const raw = map.mappings;

    while (i < raw.len) {
        if (raw[i] == SEMICOLON) {
            gen_line += 1;
            gen_col = 0;
            i += 1;
            continue;
        }
        if (raw[i] == COMMA) {
            i += 1;
            continue;
        }
        let fields: [5]i32 = .{ 0, 0, 0, 0, 0 };
        let count: usize = 0;
        while (i < raw.len && raw[i] != COMMA && raw[i] != SEMICOLON) {
            const vlq_res = try decodeVlqAt(raw, i);
            i = vlq_res.next_index;
            if (count < 5) { fields[count] = vlq_res.value; }
            count += 1;
        }
        if (count >= 1) {
            gen_col += fields[0];
            if (count >= 4) {
                orig_line += fields[2];
                orig_col += fields[3];
                let nm: ([]const u8)? = null;
                if (count >= 5) {
                    name_idx += fields[4];
                    if (name_idx >= 0 && @as(usize, @intCast(name_idx)) < map.names.len) {
                        const nu: usize = @intCast(name_idx);
                        nm = map.names[nu];
                    }
                }
                try out.append(allocator, RawMappingTuple{
                    generated_line: gen_line,
                    generated_column: gen_col,
                    source_line: orig_line,
                    source_column: orig_col,
                    name: nm,
                });
            } else {
                try out.append(allocator, RawMappingTuple.simple(gen_line, gen_col));
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn isIdentChar(ch: u8): bool {
    return isAlnum(ch) || ch == '_' || ch == '$';
}

fn isIdentStart(ch: u8): bool {
    return isAlpha(ch) || ch == '_' || ch == '$';
}

/// Generate a Metro `x_facebook_sources` `FunctionMap` by scanning JS/TS function declarations.
pub fn generateFunctionMap(allocator: std.mem.Allocator, code: []const u8): !FunctionMap {
    let names = IndexedSet.init(allocator);
    defer names.deinit();
    let builder = B64Builder.init(allocator);
    defer builder.deinit();

    // Always start with <global> at line 1, column 0
    const global_idx: i32 = @intCast(try names.indexFor("<global>"));
    try builder.startSegment(global_idx);
    try builder.append(0); // delta line from 1
    try builder.append(0); // delta col from 0

    let prev_name: i32 = global_idx;
    let prev_line: i32 = 1;
    let prev_col: i32 = 0;

    let line: i32 = 1;
    let col: i32 = 0;
    let i: usize = 0;
    const kw = "function";

    while (i < code.len) {
        if (code[i] == '\n') {
            line += 1;
            col = 0;
            i += 1;
            continue;
        }
        // Check for keyword `function`
        if (i + kw.len < code.len && std.mem.eql(u8, code[i .. i + kw.len], kw)) {
            const before_ok = (i == 0) || !isIdentChar(code[i - 1]);
            const after_ok = !isIdentChar(code[i + kw.len]);
            if (before_ok && after_ok) {
                let p = i + kw.len;
                let p_col = col + @as(i32, @intCast(kw.len));
                while (p < code.len && (code[p] == ' ' || code[p] == '\t' || code[p] == '*')) {
                    p += 1;
                    p_col += 1;
                }
                let fn_name: []const u8 = "<anonymous>";
                if (p < code.len && isIdentStart(code[p])) {
                    const start = p;
                    while (p < code.len && isIdentChar(code[p])) {
                        p += 1;
                    }
                    fn_name = code[start..p];
                }
                const n_idx: i32 = @intCast(try names.indexFor(fn_name));
                if (line > prev_line) {
                    try builder.markLines(1);
                    try builder.startSegment(n_idx - prev_name);
                    try builder.append(line - prev_line);
                    try builder.append(col);
                    prev_col = col;
                } else {
                    try builder.startSegment(n_idx - prev_name);
                    try builder.append(0);
                    try builder.append(col - prev_col);
                    prev_col = col;
                }
                prev_name = n_idx;
                prev_line = line;
            }
        }
        i += 1;
        col += 1;
    }

    const name_items = names.items();
    let owned_names = try unsafe { allocator.alloc([]const u8, name_items.len) };
    let k: usize = 0;
    while (k < name_items.len) {
        owned_names[k] = try unsafe { allocator.dupe(u8, name_items[k]) };
        k += 1;
    }
    return FunctionMap{
        names: owned_names,
        mappings: try builder.toString(allocator),
    };
}

/// Serialize a `BasicSourceMap` to standard SourceMap v3 JSON.
pub fn serializeBasicSourceMapJson(allocator: std.mem.Allocator, map: BasicSourceMap): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"version\":3,");
    if (f := map.file) {
        try out.appendSlice(allocator, "\"file\":");
        try appendJsonString(allocator, &out, f);
        try out.append(allocator, ',');
    }
    if (sr := map.source_root) {
        try out.appendSlice(allocator, "\"sourceRoot\":");
        try appendJsonString(allocator, &out, sr);
        try out.append(allocator, ',');
    }
    try out.appendSlice(allocator, "\"sources\":[");
    let i: usize = 0;
    while (i < map.sources.len) {
        if (i > 0) { try out.append(allocator, ','); }
        try appendJsonString(allocator, &out, map.sources[i]);
        i += 1;
    }
    try out.appendSlice(allocator, "],");
    if (scs := map.sources_content) {
        try out.appendSlice(allocator, "\"sourcesContent\":[");
        i = 0;
        while (i < scs.len) {
            if (i > 0) { try out.append(allocator, ','); }
            if (s := scs[i]) {
                try appendJsonString(allocator, &out, s);
            } else {
                try out.appendSlice(allocator, "null");
            }
            i += 1;
        }
        try out.appendSlice(allocator, "],");
    }
    try out.appendSlice(allocator, "\"names\":[");
    i = 0;
    while (i < map.names.len) {
        if (i > 0) { try out.append(allocator, ','); }
        try appendJsonString(allocator, &out, map.names[i]);
        i += 1;
    }
    try out.appendSlice(allocator, "],\"mappings\":\"");
    try out.appendSlice(allocator, map.mappings);
    try out.appendSlice(allocator, "\"}");
    return try out.toOwnedSlice(allocator);
}

/// Parse a SourceMap v3 JSON string into a `BasicSourceMap`.
pub fn parseBasicSourceMapJson(allocator: std.mem.Allocator, json_text: []const u8): !BasicSourceMap {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, json_text, .{}) catch {
        return SourceMapError.InvalidJson;
    };
    defer parsed.deinit();
    if (parsed.value != .object) {
        return SourceMapError.InvalidJson;
    }
    const obj = parsed.value.object;
    let file_str: ([]const u8)? = null;
    if (fv := obj.get("file")) {
        if (fv == .string) { file_str = try unsafe { allocator.dupe(u8, fv.string) }; }
    }
    let source_root: ([]const u8)? = null;
    if (rv := obj.get("sourceRoot")) {
        if (rv == .string) { source_root = try unsafe { allocator.dupe(u8, rv.string) }; }
    }
    let mappings_str: []const u8 = "";
    if (mv := obj.get("mappings")) {
        if (mv == .string) { mappings_str = try unsafe { allocator.dupe(u8, mv.string) }; }
    }
    let sources_list = std.ArrayList([]const u8).empty;
    if (sv := obj.get("sources")) {
        if (sv == .array) {
            for (item of sv.array.items) {
                if (item == .string) {
                    try sources_list.append(allocator, try unsafe { allocator.dupe(u8, item.string) });
                }
            }
        }
    }
    let names_list = std.ArrayList([]const u8).empty;
    if (nv := obj.get("names")) {
        if (nv == .array) {
            for (item of nv.array.items) {
                if (item == .string) {
                    try names_list.append(allocator, try unsafe { allocator.dupe(u8, item.string) });
                }
            }
        }
    }
    let sc_opt: ([]const ([]const u8)?)? = null;
    if (scv := obj.get("sourcesContent")) {
        if (scv == .array) {
            let sc_list = std.ArrayList(([]const u8)?).empty;
            for (item of scv.array.items) {
                if (item == .string) {
                    try sc_list.append(allocator, try unsafe { allocator.dupe(u8, item.string) });
                } else {
                    try sc_list.append(allocator, null);
                }
            }
            sc_opt = try sc_list.toOwnedSlice(allocator);
        }
    }
    return BasicSourceMap{
        version: 3,
        file: file_str,
        source_root: source_root,
        sources: try sources_list.toOwnedSlice(allocator),
        sources_content: sc_opt,
        names: try names_list.toOwnedSlice(allocator),
        mappings: mappings_str,
    };
}
