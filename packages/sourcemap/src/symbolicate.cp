// High-level symbolication, bundle sourceMappingURL manipulation, and sourcemap merging.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DebugId, NO_ID } from "./errors.cp";
import { DecodedMap, RawToken, SourceMap, SourceMapIndex, SourceMapSection, Token } from "./types.cp";
import { encodeDataUrl } from "./codec.cp";

/// Input stack frame (0-based line & column in minified/generated output).
pub struct StackFrame {
    pub line: u32,
    pub col: u32,
    pub minified_function: ([]const u8)?,

    pub static fn new(line: u32, col: u32, minified_function: ([]const u8)?): StackFrame {
        return StackFrame {
            .line = line,
            .col = col,
            .minified_function = minified_function,
        };
    }
}

/// Symbolicated stack frame with original source location, function name, ignore flag, and source context.
pub struct ResolvedFrame {
    pub source: ([]u8)?,
    pub src_line: u32,
    pub src_col: u32,
    pub function_name: ([]u8)?,
    pub is_ignored: bool,
    pub context_line: ([]u8)?,
    pub pre_context: std.ArrayList([]u8),
    pub post_context: std.ArrayList([]u8),
    pub debug_id: DebugId?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.source) unsafe { allocator.free(s); }
        if (f := _.function_name) unsafe { allocator.free(f); }
        if (c := _.context_line) unsafe { allocator.free(c); }
        for (i of 0.._.pre_context.items.len) unsafe { allocator.free(_.pre_context.items[i]); }
        _.pre_context.deinit(allocator);
        for (i of 0.._.post_context.items.len) unsafe { allocator.free(_.post_context.items[i]); }
        _.post_context.deinit(allocator);
    }
}

/// Symbolicates a single minified `StackFrame` against a `DecodedMap`, extracting up to `context_radius`
/// lines of pre/post source context when `sourcesContent` is embedded.
pub fn symbolicateFrame(
    allocator: std.mem.Allocator,
    decoded: *const DecodedMap,
    frame: StackFrame,
    context_radius: u32,
): (ResolvedFrame?)! {
    const tok = decoded.lookupToken(frame.line, frame.col) orelse return null;

    let res = ResolvedFrame {
        .source = null,
        .src_line = tok.getSrcLine(),
        .src_col = tok.getSrcCol(),
        .function_name = null,
        .is_ignored = false,
        .context_line = null,
        .pre_context = std.ArrayList([]u8).empty,
        .post_context = std.ArrayList([]u8).empty,
        .debug_id = decoded.getDebugId(),
    };
    errdefer res.deinit(allocator);

    if (src := tok.getSource()) {
        res.source = try unsafe { allocator.dupe(u8, src) };
    }
    if (tok.getSrcId() != NO_ID) {
        res.is_ignored = tok.sm.isIgnoredSource(tok.getSrcId());
    }

    // Function name resolution order: Hermes scope > token name > SourceView heuristic > minified fallback
    let resolved_fn: ([]const u8)? = null;
    switch (decoded.*) {
        .hermes => |*h| {
            resolved_fn = h.getScopeForToken(tok);
        },
        else => {},
    }
    if (resolved_fn == null) {
        resolved_fn = tok.getOriginalFunctionName();
    }
    if (resolved_fn == null) {
        resolved_fn = frame.minified_function;
    }
    if (fn_name := resolved_fn) {
        res.function_name = try unsafe { allocator.dupe(u8, fn_name) };
    }

    // Extract source context lines if SourceView is available
    if (sv := tok.getSourceView()) {
        const target_line = tok.getSrcLine();
        if (cl := sv.getLine(target_line)) {
            res.context_line = try unsafe { allocator.dupe(u8, cl) };
        }
        if (context_radius > 0) {
            const start_pre: u32 = if (target_line > context_radius) target_line - context_radius else 0;
            let l = start_pre;
            while (l < target_line) {
                if (pl := sv.getLine(l)) {
                    try res.pre_context.append(allocator, try unsafe { allocator.dupe(u8, pl) });
                }
                l += 1;
            }
            const end_post = target_line + context_radius;
            let p = target_line + 1;
            while (p <= end_post) {
                if (postl := sv.getLine(p)) {
                    try res.post_context.append(allocator, try unsafe { allocator.dupe(u8, postl) });
                } else {
                    break;
                }
                p += 1;
            }
        }
    }

    return res;
}

/// Symbolicates an entire slice of `StackFrame`s, preserving 1:1 ordering (`null` for unmapped frames).
pub fn symbolicateTrace(
    allocator: std.mem.Allocator,
    decoded: *const DecodedMap,
    frames: []const StackFrame,
    context_radius: u32,
): ([]ResolvedFrame?)! {
    let out = try unsafe { allocator.alloc(ResolvedFrame?, frames.len) };
    for (i of 0..frames.len) out[i] = null;
    errdefer {
        for (i of 0..frames.len) {
            if (out[i] != null) out[i].?.deinit(allocator);
        }
        unsafe { allocator.free(out); }
    }
    for (i of 0..frames.len) {
        out[i] = try symbolicateFrame(allocator, decoded, frames[i], context_radius);
    }
    return out;
}

/// Entry describing one chunk in a concatenated bundle for `mergeSourceMaps`.
pub struct BundleChunk {
    pub offset_line: u32,
    pub offset_col: u32,
    pub map: *const SourceMap,
}

/// Concatenates multiple `SourceMap` chunks at their bundle offsets into a single flattened `SourceMap`.
pub fn mergeSourceMaps(
    allocator: std.mem.Allocator,
    output_file: ([]const u8)?,
    chunks: []const BundleChunk,
): SourceMap! {
    let out = SourceMap.init();
    errdefer out.deinit(allocator);
    try out.setFile(allocator, output_file);

    let src_map = std.StringHashMap(u32).init(allocator);
    defer src_map.deinit();
    let name_map = std.StringHashMap(u32).init(allocator);
    defer name_map.deinit();

    for (ci of 0..chunks.len) {
        const chunk = chunks[ci];
        const sm = chunk.map;

        let src_remap = try unsafe { allocator.alloc(u32, sm.sources.items.len) };
        defer { unsafe { allocator.free(src_remap); } }
        for (i of 0..sm.sources.items.len) {
            const s = sm.sources.items[i];
            if (existing := src_map.get(s)) {
                src_remap[i] = existing;
            } else {
                const new_id: u32 = @intCast(out.sources.items.len);
                const owned = try unsafe { allocator.dupe(u8, s) };
                try out.sources.append(allocator, owned);
                try src_map.put(owned, new_id);
                if (i < sm.source_contents.items.len) {
                    try out.setSourceContents(allocator, new_id, sm.source_contents.items[i]);
                } else {
                    try out.source_contents.append(allocator, null);
                    try out.source_views.append(allocator, null);
                }
                if (sm.isIgnoredSource(@intCast(i))) {
                    try out.addToIgnoreList(allocator, new_id);
                }
                src_remap[i] = new_id;
            }
        }

        let name_remap = try unsafe { allocator.alloc(u32, sm.names.items.len) };
        defer { unsafe { allocator.free(name_remap); } }
        for (i of 0..sm.names.items.len) {
            const nm = sm.names.items[i];
            if (existing := name_map.get(nm)) {
                name_remap[i] = existing;
            } else {
                const new_id: u32 = @intCast(out.names.items.len);
                const owned = try unsafe { allocator.dupe(u8, nm) };
                try out.names.append(allocator, owned);
                try name_map.put(owned, new_id);
                name_remap[i] = new_id;
            }
        }

        for (ti of 0..sm.tokens.items.len) {
            const tok = sm.tokens.items[ti];
            const dst_line = tok.dst_line + chunk.offset_line;
            const dst_col = if (tok.dst_line == 0) tok.dst_col + chunk.offset_col else tok.dst_col;
            const sid = if (tok.src_id != NO_ID and tok.src_id < src_remap.len)
                src_remap[@as(usize, tok.src_id)]
            else
                NO_ID;
            const nid = if (tok.name_id != NO_ID and tok.name_id < name_remap.len)
                name_remap[@as(usize, tok.name_id)]
            else
                NO_ID;
            try out.tokens.append(allocator, RawToken {
                .dst_line = dst_line,
                .dst_col = dst_col,
                .src_line = tok.src_line,
                .src_col = tok.src_col,
                .src_id = sid,
                .name_id = nid,
                .is_range = tok.is_range,
            });
        }
    }

    try out.rebuildIndex(allocator);
    return out;
}

/// Strips any `//# sourceMappingURL=...` or `//@ sourceMappingURL=...` comment lines from JS source.
pub fn stripSourceMapComments(allocator: std.mem.Allocator, js_source: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    let first = true;
    let it = std.mem.splitScalar(u8, js_source, '\n');
    while (line := it.next()) {
        const trimmed = std.mem.trimEnd(u8, line, "\r");
        if (std.mem.startsWith(u8, trimmed, "//# sourceMappingURL=") or
            std.mem.startsWith(u8, trimmed, "//@ sourceMappingURL="))
        {
            continue;
        }
        if (!first) try out.appendByte('\n');
        first = false;
        try out.appendSlice(line);
    }
    return out.toOwnedSlice();
}

/// Appends an inline base64 data-URL `//# sourceMappingURL=...` comment to a JavaScript bundle.
pub fn appendInlineSourceMapComment(
    allocator: std.mem.Allocator,
    js_source: []const u8,
    sm: *const SourceMap,
): ([]u8)! {
    const data_url = try encodeDataUrl(allocator, sm);
    defer { unsafe { allocator.free(data_url); } }
    const needs_nl = js_source.len > 0 and js_source[js_source.len - 1] != '\n';
    if (needs_nl) {
        return std.fmt.allocPrint(allocator, "{s}\n//# sourceMappingURL={s}\n", .{ js_source, data_url });
    }
    return std.fmt.allocPrint(allocator, "{s}//# sourceMappingURL={s}\n", .{ js_source, data_url });
}
