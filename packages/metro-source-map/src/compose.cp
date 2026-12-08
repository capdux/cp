// metro-source-map/src/compose.cp — Multi-stage SourceMap composition (composeSourceMaps)
const std = @import("std");
import {
    SourceMapError,
    GREATEST_LOWER_BOUND,
    GeneratedPosition,
    OriginalPosition,
    Mapping,
    BasicSourceMap,
    MixedSourceMap,
    FunctionMap,
    compareNullableStrings,
} from "./types.cp";
import { B64Builder, IndexedSet } from "./b64Builder.cp";
import { Consumer } from "./consumer.cp";

struct ComposedEntry {
    gen_line: i32,
    gen_col: i32,
    source_idx: i32,
    orig_line: i32,
    orig_col: i32,
    name_idx: i32,
}

fn findOriginalPositionChain(
    earlier_consumers: []Consumer,
    start_line: i32,
    start_col: i32,
): !OriginalPosition {
    let cur = OriginalPosition{
        line: start_line,
        column: start_col,
        source: null,
        name: null,
    };
    let i: usize = 0;
    while (i < earlier_consumers.len) {
        cur = try earlier_consumers[i].originalPositionFor(GeneratedPosition{
            line: cur.line,
            column: cur.column,
            bias: GREATEST_LOWER_BOUND,
        });
        if (cur.line == null || cur.column == null) {
            return cur;
        }
        i += 1;
    }
    return cur;
}

fn compareComposed(
    entries: []const ComposedEntry,
    sources: []const []const u8,
    names: []const []const u8,
    a_idx: usize,
    b_idx: usize,
): i32 {
    const a = entries[a_idx];
    const b = entries[b_idx];
    if (a.gen_line != b.gen_line) { return if (a.gen_line < b.gen_line) -1 else 1; }
    if (a.gen_col != b.gen_col) { return if (a.gen_col < b.gen_col) -1 else 1; }
    const sa: ([]const u8)? = if (a.source_idx < 0) null else sources[@as(usize, @intCast(a.source_idx))];
    const sb: ([]const u8)? = if (b.source_idx < 0) null else sources[@as(usize, @intCast(b.source_idx))];
    const scmp = compareNullableStrings(sa, sb);
    if (scmp != 0) { return scmp; }
    if (a.orig_line != b.orig_line) { return if (a.orig_line < b.orig_line) -1 else 1; }
    if (a.orig_col != b.orig_col) { return if (a.orig_col < b.orig_col) -1 else 1; }
    const na: ([]const u8)? = if (a.name_idx < 0) null else names[@as(usize, @intCast(a.name_idx))];
    const nb: ([]const u8)? = if (b.name_idx < 0) null else names[@as(usize, @intCast(b.name_idx))];
    return compareNullableStrings(na, nb);
}

fn sortOrderIndices(
    order: []usize,
    entries: []const ComposedEntry,
    sources: []const []const u8,
    names: []const []const u8,
) {
    // Insertion / shell sort — stable and allocation-free
    let gap: usize = order.len / 2;
    while (gap > 0) {
        let i = gap;
        while (i < order.len) {
            const temp = order[i];
            let j = i;
            while (j >= gap && compareComposed(entries, sources, names, order[j - gap], temp) > 0) {
                order[j] = order[j - gap];
                j -= gap;
            }
            order[j] = temp;
            i += 1;
        }
        gap = gap / 2;
    }
}

/// Compose a chain of SourceMaps `[original -> ... -> final]` into a single BasicSourceMap.
pub fn composeSourceMaps(allocator: std.mem.Allocator, maps: []const MixedSourceMap): !BasicSourceMap {
    if (maps.len < 1) {
        return SourceMapError.EmptyComposeInput;
    }

    // Build consumers in reverse order (final map first, original map last)
    let consumers = try allocator.alloc(Consumer, maps.len);
    let init_count: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < init_count) {
            consumers[k].deinit();
            k += 1;
        }
        allocator.free(consumers);
    }
    let idx: usize = 0;
    while (idx < maps.len) {
        consumers[idx] = try Consumer.init(allocator, maps[maps.len - 1 - idx]);
        init_count += 1;
        idx += 1;
    }
    defer {
        let k: usize = 0;
        while (k < consumers.len) {
            consumers[k].deinit();
            k += 1;
        }
        allocator.free(consumers);
    }

    let source_set = IndexedSet.init(allocator);
    defer source_set.deinit();
    let name_set = IndexedSet.init(allocator);
    defer name_set.deinit();
    let entries = std.ArrayList(ComposedEntry).empty;
    defer entries.deinit(allocator);

    let sorted = true;
    const earlier = consumers[1..];
    const outer_mappings = try consumers[0].generatedMappings();

    let pending: Mapping? = null;
    let mi: usize = 0;
    while (mi <= outer_mappings.len) {
        let emit_now: Mapping? = null;
        if (mi < outer_mappings.len) {
            const cur_m = outer_mappings[mi];
            if (p := pending) {
                if (p.generated_line != cur_m.generated_line || p.generated_column != cur_m.generated_column) {
                    emit_now = p;
                }
            }
            pending = cur_m;
        } else {
            emit_now = pending;
        }

        if (m := emit_now) {
            let orig_line: i32? = null;
            let orig_col: i32? = null;
            let src: ([]const u8)? = null;
            let name: ([]const u8)? = null;

            if (m.original_line != null && m.original_column != null) {
                if (earlier.len == 0) {
                    orig_line = m.original_line;
                    orig_col = m.original_column;
                    src = m.source;
                    name = m.name;
                } else {
                    const resolved = try findOriginalPositionChain(earlier, m.original_line.?, m.original_column.?);
                    orig_line = resolved.line;
                    orig_col = resolved.column;
                    src = resolved.source;
                    name = resolved.name;
                }
            }

            if (m.generated_line <= 0 || m.generated_column < 0) {
                return SourceMapError.InvalidMapping;
            }
            if (orig_line != null) {
                if (orig_line.? <= 0 || (orig_col ?? 0) < 0 || src == null) {
                    return SourceMapError.InvalidMapping;
                }
            }

            if (entries.items.len > 0) {
                const prev = entries.items[entries.items.len - 1];
                if (m.generated_line < prev.gen_line ||
                    (m.generated_line == prev.gen_line && m.generated_column < prev.gen_col)) {
                    sorted = false;
                }
            }

            let src_idx: i32 = -1;
            let o_line: i32 = 0;
            let o_col: i32 = 0;
            if (orig_line != null && src != null) {
                src_idx = @intCast(try source_set.indexFor(src.?));
                o_line = orig_line.?;
                o_col = orig_col ?? 0;
            }
            let n_idx: i32 = -1;
            if (nm := name) {
                n_idx = @intCast(try name_set.indexFor(nm));
            }
            try entries.append(allocator, ComposedEntry{
                gen_line: m.generated_line,
                gen_col: m.generated_column,
                source_idx: src_idx,
                orig_line: o_line,
                orig_col: o_col,
                name_idx: n_idx,
            });
        }
        mi += 1;
    }

    let order: ([]usize)? = null;
    defer if (ord := order) { allocator.free(ord); }
    if (!sorted) {
        let ord = try allocator.alloc(usize, entries.items.len);
        let k: usize = 0;
        while (k < ord.len) { ord[k] = k; k += 1; }
        sortOrderIndices(ord, entries.items, source_set.items(), name_set.items());
        order = ord;
    }

    let builder = B64Builder.init(allocator);
    defer builder.deinit();

    let prev_gen_line: i32 = 1;
    let prev_gen_col: i32 = 0;
    let prev_src: i32 = 0;
    let prev_orig_line: i32 = 0;
    let prev_orig_col: i32 = 0;
    let prev_name: i32 = 0;
    let has_prev = false;
    let prev_entry = ComposedEntry{ gen_line: 0, gen_col: 0, source_idx: -1, orig_line: 0, orig_col: 0, name_idx: -1 };

    let pos: usize = 0;
    while (pos < entries.items.len) {
        const e_idx = if (order != null) order.?[pos] else pos;
        const e = entries.items[e_idx];
        if (has_prev &&
            e.gen_line == prev_entry.gen_line &&
            e.gen_col == prev_entry.gen_col &&
            e.source_idx == prev_entry.source_idx &&
            e.orig_line == prev_entry.orig_line &&
            e.orig_col == prev_entry.orig_col &&
            e.name_idx == prev_entry.name_idx) {
            pos += 1;
            continue;
        }
        has_prev = true;
        prev_entry = e;

        if (e.gen_line != prev_gen_line) {
            try builder.markLines(@intCast(e.gen_line - prev_gen_line));
            prev_gen_line = e.gen_line;
            prev_gen_col = 0;
        }
        try builder.startSegment(e.gen_col - prev_gen_col);
        prev_gen_col = e.gen_col;

        if (e.source_idx >= 0) {
            try builder.append(e.source_idx - prev_src);
            prev_src = e.source_idx;
            const orig_line0 = e.orig_line - 1;
            try builder.append(orig_line0 - prev_orig_line);
            prev_orig_line = orig_line0;
            try builder.append(e.orig_col - prev_orig_col);
            prev_orig_col = e.orig_col;
            if (e.name_idx >= 0) {
                try builder.append(e.name_idx - prev_name);
                prev_name = e.name_idx;
            }
        }
        pos += 1;
    }

    // Collect owned source strings, sourcesContent, and metadata from original map
    const src_items = source_set.items();
    let owned_sources = try allocator.alloc([]const u8, src_items.len);
    let owned_contents = try allocator.alloc(([]const u8)?, src_items.len);
    let any_content = false;
    let si: usize = 0;
    while (si < src_items.len) {
        owned_sources[si] = try allocator.dupe(u8, src_items[si]);
        const c = try consumers[consumers.len - 1].sourceContentFor(src_items[si]);
        if (c != null) { any_content = true; }
        owned_contents[si] = c;
        si += 1;
    }
    if (!any_content) {
        allocator.free(owned_contents);
    }

    const name_items = name_set.items();
    let owned_names = try allocator.alloc([]const u8, name_items.len);
    let ni: usize = 0;
    while (ni < name_items.len) {
        owned_names[ni] = try allocator.dupe(u8, name_items[ni]);
        ni += 1;
    }

    const xfb: ([]const FunctionMap?)? = if (maps[0].kind == SourceMapKind.Basic) maps[0].basic.?.x_facebook_sources else null;
    const xig: ([]const usize)? = if (maps[0].kind == SourceMapKind.Basic) maps[0].basic.?.x_google_ignore_list else null;

    return BasicSourceMap{
        version: 3,
        file: consumers[0].file,
        sources: owned_sources,
        sources_content: if (any_content) owned_contents else null,
        names: owned_names,
        mappings: try builder.toString(allocator),
        x_facebook_sources: xfb,
        x_google_ignore_list: xig,
    };
}
