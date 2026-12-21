// metro-symbolicate/src/symbolication.cp — Core SymbolicationContext, stack trace, profiler map, attribution, Chrome trace, and heap snapshot symbolication
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isDigit, strEq } from "cap:ascii";
import { exists, readFileSync, writeFileSync } from "cap:fs";
import {
    GeneratedPosition,
    MixedSourceMap,
    Consumer,
    appendJsonString,
} from "../../metro-source-map/src/index.cp";
import { GoogleIgnoreListConsumer } from "./googleIgnoreList.cp";
import { SourceMetadataMapConsumer } from "./sourceMetadataMap.cp";
import { ChromeHeapSnapshotProcessor } from "./chromeHeapSnapshot.cp";

pub err SymbolicationError {
    InvalidTraceFormat,
    FileNotFound,
    InvalidArguments,
    OutOfMemory,
}

pub enum NameSource {
    FunctionNames,
    IdentifierNames,
}

pub struct SymbolicationOptions {
    pub input_line_start: i32 = 1,
    pub input_column_start: i32 = 0,
    pub output_line_start: i32 = 1,
    pub output_column_start: i32 = 0,
    pub name_source: NameSource = NameSource.FunctionNames,
}

pub struct ModuleIds {
    pub segment_id: u32 = 0,
    pub local_id: u32? = null,
}

pub const UNKNOWN_MODULE_IDS: ModuleIds = ModuleIds{
    segment_id: 0,
    local_id: null,
};

pub struct OriginalPositionDetails {
    pub source: ([]const u8)? = null,
    pub line: i32? = null,
    pub column: i32? = null,
    pub name: ([]const u8)? = null,
    pub function_name: ([]const u8)? = null,
    pub is_ignored: bool = false,
}

pub struct AttributionLocation {
    pub filename: ([]const u8)? = null,
    pub line: i32? = null,
    pub column: i32? = null,
    pub virtual_offset: i32? = null,
    pub bytecode_size: i32? = null,
}

pub struct ResolvedAttribution {
    pub file: ([]const u8)? = null,
    pub line: i32? = null,
    pub column: i32? = null,
}

/// Parse RAM-bundle module filenames (`seg-local.js` or `local.js`) into `ModuleIds`.
pub fn parseSingleMapFileName(file_name: []const u8): ModuleIds {
    // Strip directory prefix
    let base_start: usize = 0;
    let i: usize = 0;
    while (i < file_name.len) {
        if (file_name[i] == '/' || file_name[i] == '\\') {
            base_start = i + 1;
        }
        i += 1;
    }
    const base = file_name[base_start..];
    if (!std.mem.endsWith(u8, base, ".js")) {
        return UNKNOWN_MODULE_IDS;
    }
    const stem = base[0 .. base.len - 3];
    if (stem.len == 0) { return UNKNOWN_MODULE_IDS; }

    if (dash := std.mem.indexOfScalar(u8, stem, '-')) {
        const seg = std.fmt.parseInt(u32, stem[0..dash], 10) catch return UNKNOWN_MODULE_IDS;
        const loc = std.fmt.parseInt(u32, stem[dash + 1 ..], 10) catch return UNKNOWN_MODULE_IDS;
        return ModuleIds{ segment_id: seg, local_id: loc };
    }
    const loc = std.fmt.parseInt(u32, stem, 10) catch return UNKNOWN_MODULE_IDS;
    return ModuleIds{ segment_id: 0, local_id: loc };
}

fn parsePositiveInt(s: []const u8): i32? {
    if (s.len == 0) { return null; }
    let val: i32 = 0;
    for (ch of s) {
        if (!isDigit(ch)) { return null; }
        val = val * 10 + @as(i32, @intCast(ch - '0'));
    }
    return val;
}

/// Main Metro symbolication context (`SymbolicationContext`).
pub struct SymbolicationContext {
    allocator: std.mem.Allocator,
    pub options: SymbolicationOptions,
    consumer: Consumer,
    metadata_consumer: SourceMetadataMapConsumer,
    ignore_list_consumer: GoogleIgnoreListConsumer,

    pub static fn init(
        allocator: std.mem.Allocator,
        source_map: MixedSourceMap,
        options: SymbolicationOptions,
    ): !SymbolicationContext {
        let cons = try Consumer.init(allocator, source_map);
        errdefer cons.deinit();
        return SymbolicationContext{
            allocator: allocator,
            options: options,
            consumer: cons,
            metadata_consumer: SourceMetadataMapConsumer.init(allocator, source_map),
            ignore_list_consumer: GoogleIgnoreListConsumer.init(allocator, source_map),
        };
    }

    pub fn deinit(*_) {
        _.consumer.deinit();
        _.metadata_consumer.deinit();
        _.ignore_list_consumer.deinit();
    }

    /// Resolve full original position details including `x_facebook_sources` function name and `x_google_ignoreList`.
    pub fn getOriginalPositionDetailsFor(*_, line_number: i32?, column_number: i32?, _module_ids: ModuleIds?): !OriginalPositionDetails {
        if (line_number == null || column_number == null) {
            return OriginalPositionDetails{};
        }
        const adj_line = line_number.? - _.options.input_line_start + 1;
        const adj_col = column_number.? - _.options.input_column_start;
        const orig = try _.consumer.originalPositionFor(GeneratedPosition{
            line: adj_line,
            column: adj_col,
        });
        if (orig.source == null && orig.line == null) {
            return OriginalPositionDetails{};
        }
        let fn_name: ([]const u8)? = null;
        if (_.options.name_source == NameSource.FunctionNames) {
            fn_name = try _.metadata_consumer.functionNameFor(orig.source, orig.line, orig.column);
        }
        const ignored = try _.ignore_list_consumer.isIgnored(orig.source);
        const out_line: i32? = if (orig.line != null) orig.line.? - 1 + _.options.output_line_start else null;
        const out_col: i32? = if (orig.column != null) orig.column.? + _.options.output_column_start else null;
        const effective_name: ([]const u8)? = if (fn_name != null) fn_name else orig.name;

        return OriginalPositionDetails{
            source: orig.source,
            line: out_line,
            column: out_col,
            name: effective_name,
            function_name: fn_name,
            is_ignored: ignored,
        };
    }

    /// Resolve original position (`source`, `line`, `column`, `name`).
    pub fn getOriginalPositionFor(*_, line_number: i32?, column_number: i32?, module_ids: ModuleIds?): !OriginalPositionDetails {
        return try _.getOriginalPositionDetailsFor(line_number, column_number, module_ids);
    }

    /// Symbolicate a single stack frame line (supports `fn@file:line:col`, `at fn (file:line:col)`, and `file:line:col`).
    pub fn symbolicateLine(*_, allocator: std.mem.Allocator, line_text: []const u8): ![]u8 {
        // Find trailing `:line:col` pattern inside line_text
        let last_colon: usize? = null;
        let prev_colon: usize? = null;
        let end_idx: usize = line_text.len;

        // Trim optional trailing ')' for V8/Hermes `at foo (bundle.js:1:2)` frames
        if (end_idx > 0 && line_text[end_idx - 1] == ')') {
            end_idx -= 1;
        }
        let i = end_idx;
        while (i > 0) {
            i -= 1;
            if (line_text[i] == ':') {
                if (last_colon == null) {
                    last_colon = i;
                } else {
                    prev_colon = i;
                    break;
                }
            }
        }
        if (last_colon == null || prev_colon == null) {
            return try unsafe { allocator.dupe(u8, line_text) };
        }
        const lc = last_colon.?;
        const pc = prev_colon.?;
        const line_num = parsePositiveInt(line_text[pc + 1 .. lc]) ?? return try unsafe { allocator.dupe(u8, line_text) };
        const col_num = parsePositiveInt(line_text[lc + 1 .. end_idx]) ?? return try unsafe { allocator.dupe(u8, line_text) };

        // Extract optional filename before prev_colon
        let fname_start = pc;
        while (fname_start > 0 && line_text[fname_start - 1] != '@' &&
               line_text[fname_start - 1] != ' ' && line_text[fname_start - 1] != '(') {
            fname_start -= 1;
        }
        const fname = line_text[fname_start..pc];
        const mids = parseSingleMapFileName(fname);
        const orig = try _.getOriginalPositionFor(line_num, col_num, mids);

        const src_str = orig.source ?? "null";
        const name_str = orig.name ?? "null";
        let line_buf: [24]u8 = undefined;
        const line_str = if (orig.line != null)
            std.fmt.bufPrint(&line_buf, "{d}", .{orig.line.?}) catch "null"
        else
            "null";

        return try std.fmt.allocPrint(allocator, "{s}:{s}:{s}", .{ src_str, line_str, name_str });
    }

    /// Symbolicate a multi-line stack trace string (`symbolicate`).
    pub fn symbolicate(*_, allocator: std.mem.Allocator, stack_trace: []const u8): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let start: usize = 0;
        let first = true;
        while (start <= stack_trace.len) {
            const nl = std.mem.indexOfScalarPos(u8, stack_trace, start, '\n') ?? stack_trace.len;
            const raw_line = stack_trace[start..nl];
            const clean_line = if (raw_line.len > 0 && raw_line[raw_line.len - 1] == '\r')
                raw_line[0 .. raw_line.len - 1]
            else
                raw_line;
            if (!first) { try out.appendByte('\n'); }
            first = false;
            const sym = try _.symbolicateLine(allocator, clean_line);
            defer { unsafe { allocator.free(sym); } }
            try out.appendSlice(sym);
            if (nl >= stack_trace.len) { break; }
            start = nl + 1;
        }
        return try out.toOwnedSlice();
    }

    /// Symbolicate a profiler map content (`<trampoline> <js_name> <offset>` per line).
    pub fn symbolicateProfilerMapContent(*_, allocator: std.mem.Allocator, content: []const u8): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let start: usize = 0;
        let first = true;
        while (start < content.len) {
            const nl = std.mem.indexOfScalarPos(u8, content, start, '\n') ?? content.len;
            const line = content[start..nl];
            if (line.len == 0) {
                if (nl >= content.len) { break; }
                start = nl + 1;
                continue;
            }
            if (!first) { try out.appendByte('\n'); }
            first = false;

            const sp1 = std.mem.indexOfScalar(u8, line, ' ');
            const sp2 = if (sp1 != null) std.mem.indexOfScalarPos(u8, line, sp1.? + 1, ' ') else null;
            if (sp1 == null || sp2 == null) {
                try out.appendSlice(line);
            } else {
                const trampoline = line[0..sp1.?];
                const js_name = line[sp1.? + 1 .. sp2.?];
                const offset_opt = parsePositiveInt(line[sp2.? + 1 ..]);
                if (offset_opt == null || offset_opt.? == 0) {
                    const fallback = try std.fmt.allocPrint(allocator, "{s} {s}", .{ trampoline, trampoline });
                    defer { unsafe { allocator.free(fallback); } }
                    try out.appendSlice(fallback);
                } else {
                    const orig = try _.getOriginalPositionFor(_.options.input_line_start, offset_opt.?, null);
                    const eff_name = orig.name ?? js_name;
                    const eff_src = orig.source ?? "";
                    const eff_line = orig.line ?? 0;
                    const eff_col = orig.column ?? 0;
                    const formatted = try std.fmt.allocPrint(
                        allocator,
                        "{s} {s}::{s}:{d}:{d}",
                        .{ trampoline, eff_name, eff_src, eff_line, eff_col },
                    );
                    defer { unsafe { allocator.free(formatted); } }
                    try out.appendSlice(formatted);
                }
            }
            if (nl >= content.len) { break; }
            start = nl + 1;
        }
        return try out.toOwnedSlice();
    }

    /// Symbolicate a profiler map file from disk (`symbolicateProfilerMap`).
    pub fn symbolicateProfilerMap(*_, allocator: std.mem.Allocator, map_file: []const u8): ![]u8 {
        if (!exists(map_file)) {
            return SymbolicationError.FileNotFound;
        }
        const content = readFileSync(map_file);
        return try _.symbolicateProfilerMapContent(allocator, content);
    }

    /// Symbolicate an attribution location, scanning bytecode range if needed (`symbolicateAttribution`).
    pub fn symbolicateAttribution(*_, loc: AttributionLocation): !ResolvedAttribution {
        const line = loc.line ?? _.options.input_line_start;
        let col: i32 = loc.column ?? (loc.virtual_offset ?? 0);
        const file_ids: ModuleIds? = if (loc.filename != null) parseSingleMapFileName(loc.filename.?) else null;

        let orig = try _.getOriginalPositionFor(line, col, file_ids);
        const is_bc_range = (loc.bytecode_size != null) && (loc.virtual_offset != null) && (loc.column == null);
        if (is_bc_range) {
            const limit = loc.virtual_offset.? + loc.bytecode_size.?;
            while (orig.source == null && col + 1 < limit) {
                col += 1;
                orig = try _.getOriginalPositionFor(line, col, file_ids);
            }
        }
        return ResolvedAttribution{
            file: orig.source,
            line: orig.line,
            column: orig.column,
        };
    }

    /// Symbolicate `trace_function_infos` inside a `ChromeHeapSnapshotProcessor`.
    pub fn symbolicateHeapSnapshot(*_, processor: *ChromeHeapSnapshotProcessor): !usize {
        let iter = try processor.traceFunctionInfos();
        let updated: usize = 0;
        while (true) {
            let rec_opt = try iter.next();
            if (rec_opt == null) { break; }
            let rec = rec_opt.?;
            const line_num: i32 = @intCast(try rec.getNumber("line"));
            const col_num: i32 = @intCast(try rec.getNumber("column"));
            const script_name = try rec.getString("script_name");
            const mids = parseSingleMapFileName(script_name);
            const orig = try _.getOriginalPositionDetailsFor(line_num, col_num, mids);
            if (src := orig.source) {
                try rec.setString("script_name", src);
                if (nm := orig.name) {
                    try rec.setString("name", nm);
                }
                if (ol := orig.line) {
                    try rec.setNumber("line", @intCast(ol));
                }
                if (oc := orig.column) {
                    try rec.setNumber("column", @intCast(oc));
                }
                updated += 1;
            }
        }
        return updated;
    }

    /// Symbolicate a Chrome trace JSON payload containing `stackFrames`, returning updated JSON.
    pub fn symbolicateChromeTraceJson(*_, allocator: std.mem.Allocator, trace_json: []const u8): ![]u8 {
        const parsed = std.json.parseFromSlice(std.json.Value, allocator, trace_json, .{}) catch {
            return SymbolicationError.InvalidTraceFormat;
        };
        defer parsed.deinit();
        if (parsed.value != .object) {
            return SymbolicationError.InvalidTraceFormat;
        }
        const frames_val = parsed.value.object.get("stackFrames") ?? return SymbolicationError.InvalidTraceFormat;
        if (frames_val != .object) {
            return SymbolicationError.InvalidTraceFormat;
        }

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"stackFrames\":{");
        let it = frames_val.object.iterator();
        let first = true;
        while (entry := it.next()) {
            if (!first) { try out.append(allocator, ','); }
            first = false;
            try appendJsonString(allocator, &out, entry.key_ptr.*);
            try out.appendSlice(allocator, ":{");
            const frame_obj = entry.value_ptr.*;
            let orig_name: []const u8 = "unknown";
            let line_opt: i32? = null;
            let col_opt: i32? = null;
            if (frame_obj == .object) {
                if (nv := frame_obj.object.get("name")) {
                    if (nv == .string) { orig_name = nv.string; }
                }
                if (lv := frame_obj.object.get("line")) {
                    if (lv == .integer) { line_opt = @intCast(lv.integer); }
                }
                if (cv := frame_obj.object.get("column")) {
                    if (cv == .integer) { col_opt = @intCast(cv.integer); }
                }
                if (line_opt == null) {
                    if (fv := frame_obj.object.get("funcVirtAddr")) {
                        if (ov := frame_obj.object.get("offset")) {
                            if (fv == .integer && ov == .integer) {
                                line_opt = _.options.input_line_start;
                                col_opt = @intCast(fv.integer + ov.integer);
                            }
                        }
                    }
                }
            }
            const orig = try _.getOriginalPositionDetailsFor(line_opt, col_opt, null);
            const fname = orig.function_name ?? (orig.name ?? orig_name);
            const src_str = orig.source ?? "null";
            const label = if (orig.line != null && orig.column != null)
                try std.fmt.allocPrint(allocator, "{s}({s}:{d}:{d})", .{ fname, src_str, orig.line.?, orig.column.? })
            else
                try std.fmt.allocPrint(allocator, "{s}({s}:null:null)", .{ fname, src_str });
            defer { unsafe { allocator.free(label); } }
            try out.appendSlice(allocator, "\"name\":");
            try appendJsonString(allocator, &out, label);
            try out.append(allocator, '}');
        }
        try out.appendSlice(allocator, "}}");
        return try out.toOwnedSlice(allocator);
    }

    /// Symbolicate a Chrome trace file on disk in place (`symbolicateChromeTrace`).
    pub fn symbolicateChromeTrace(*_, allocator: std.mem.Allocator, trace_file: []const u8): !void {
        if (!exists(trace_file)) {
            return SymbolicationError.FileNotFound;
        }
        const raw = readFileSync(trace_file);
        const updated = try _.symbolicateChromeTraceJson(allocator, raw);
        defer { unsafe { allocator.free(updated); } }
        writeFileSync(trace_file, updated);
    }
}

pub fn createContext(
    allocator: std.mem.Allocator,
    source_map: MixedSourceMap,
    options: SymbolicationOptions,
): !SymbolicationContext {
    return try SymbolicationContext.init(allocator, source_map, options);
}

/// Multi-file directory-backed symbolication context (`unstable_createDirectoryContext`).
/// Caches per-bundle `SymbolicationContext` instances keyed by bundle filename.
pub struct DirectorySymbolicationContext {
    allocator: std.mem.Allocator,
    pub root_dir: []const u8,
    pub options: SymbolicationOptions,
    contexts: std.StringHashMap(SymbolicationContext),
    owned_keys: std.ArrayList([]u8),

    pub static fn init(
        allocator: std.mem.Allocator,
        root_dir: []const u8,
        options: SymbolicationOptions,
    ): DirectorySymbolicationContext {
        return DirectorySymbolicationContext{
            allocator: allocator,
            root_dir: root_dir,
            options: options,
            contexts: std.StringHashMap(SymbolicationContext).init(allocator),
            owned_keys: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.contexts.valueIterator();
        while (ctx_ptr := it.next()) {
            ctx_ptr.deinit();
        }
        _.contexts.deinit();
        for (k of _.owned_keys.items) {
            unsafe { _.allocator.free(k); }
        }
        _.owned_keys.deinit(_.allocator);
    }

    /// Register a pre-loaded source map for a bundle filename inside this directory context.
    pub fn registerMap(*_, bundle_name: []const u8, source_map: MixedSourceMap): !void {
        if (_.contexts.contains(bundle_name)) {
            return;
        }
        const key_copy = try unsafe { _.allocator.dupe(u8, bundle_name) };
        errdefer { unsafe { _.allocator.free(key_copy); } }
        let ctx = try SymbolicationContext.init(_.allocator, source_map, _.options);
        errdefer ctx.deinit();
        try _.owned_keys.append(_.allocator, key_copy);
        try _.contexts.put(key_copy, ctx);
    }

    /// Look up original position for a specific bundle filename, line, and column.
    pub fn getOriginalPositionFor(*_, bundle_name: []const u8, line_number: i32?, column_number: i32?): !OriginalPositionDetails {
        if (ctx_ptr := _.contexts.getPtr(bundle_name)) {
            return try ctx_ptr.getOriginalPositionFor(line_number, column_number, null);
        }
        return OriginalPositionDetails{};
    }

    /// Returns the number of registered bundle maps in this directory context.
    pub fn count(): usize {
        return _.contexts.count();
    }
}

pub fn createDirectoryContext(
    allocator: std.mem.Allocator,
    root_dir: []const u8,
    options: SymbolicationOptions,
): DirectorySymbolicationContext {
    return DirectorySymbolicationContext.init(allocator, root_dir, options);
}
