// JSON formatting for MaxMind DB `Value` & `Metadata` and structural search-tree
// statistics (`TreeStats`, `collectTreeStats`) for diagnostics and inspection.

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { Value } from "./value.cp";
import { Metadata } from "./metadata.cp";
import { Reader } from "./reader.cp";

const HEX_CHARS: []const u8 = "0123456789abcdef";

/// Options controlling JSON output formatting.
pub struct JsonFormatOptions {
    pub pretty: bool = false,
    pub indent_spaces: u8 = 2,

    pub static fn compact(): JsonFormatOptions {
        return JsonFormatOptions { pretty: false, indent_spaces: 0 };
    }

    pub static fn prettyDefault(): JsonFormatOptions {
        return JsonFormatOptions { pretty: true, indent_spaces: 2 };
    }
}

/// Format any decoded `Value` as a valid JSON string allocated with `alloc`.
pub fn formatValueJson(alloc: std.mem.Allocator, val: *const Value, opts: JsonFormatOptions): MaxMindDbError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try writeValueJson(alloc, &out, val, opts, 0);
    return try out.toOwnedSlice(alloc);
}

/// Append a JSON representation of `val` into `out`.
pub fn writeValueJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    val: *const Value,
    opts: JsonFormatOptions,
    depth: usize,
): MaxMindDbError!void {
    switch (val.*) {
        .utf8_string => |s| {
            try writeJsonString(alloc, out, s);
        },
        .bytes => |b| {
            try out.append(alloc, '"');
            for (i of 0..b.len) {
                try out.append(alloc, HEX_CHARS[b[i] >> 4]);
                try out.append(alloc, HEX_CHARS[b[i] & 0x0f]);
            }
            try out.append(alloc, '"');
        },
        .boolean => |b| {
            try out.appendSlice(alloc, if (b) "true" else "false");
        },
        .uint16 => |v| {
            let buf: [16]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .uint32 => |v| {
            let buf: [16]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .int32 => |v| {
            let buf: [16]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .uint64 => |v| {
            let buf: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .uint128 => |v| {
            let buf: [48]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
            try out.appendSlice(alloc, s);
        },
        .float => |v| {
            if (std.math.isNan(v) or std.math.isInf(v)) {
                try out.appendSlice(alloc, "null");
            } else {
                let buf: [48]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
                try out.appendSlice(alloc, s);
            }
        },
        .double => |v| {
            if (std.math.isNan(v) or std.math.isInf(v)) {
                try out.appendSlice(alloc, "null");
            } else {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch unreachable;
                try out.appendSlice(alloc, s);
            }
        },
        .array => |items| {
            try out.append(alloc, '[');
            if (items.len > 0) {
                if (opts.pretty) try out.append(alloc, '\n');
                for (i of 0..items.len) {
                    if (opts.pretty) try writeIndent(alloc, out, depth + 1, opts.indent_spaces);
                    try writeValueJson(alloc, out, &items[i], opts, depth + 1);
                    if (i + 1 < items.len) {
                        try out.append(alloc, ',');
                    }
                    if (opts.pretty) try out.append(alloc, '\n');
                }
                if (opts.pretty) try writeIndent(alloc, out, depth, opts.indent_spaces);
            }
            try out.append(alloc, ']');
        },
        .map => |entries| {
            try out.append(alloc, '{');
            if (entries.len > 0) {
                if (opts.pretty) try out.append(alloc, '\n');
                for (i of 0..entries.len) {
                    if (opts.pretty) try writeIndent(alloc, out, depth + 1, opts.indent_spaces);
                    try writeJsonString(alloc, out, entries[i].key);
                    try out.appendSlice(alloc, if (opts.pretty) ": " else ":");
                    try writeValueJson(alloc, out, &entries[i].value, opts, depth + 1);
                    if (i + 1 < entries.len) {
                        try out.append(alloc, ',');
                    }
                    if (opts.pretty) try out.append(alloc, '\n');
                }
                if (opts.pretty) try writeIndent(alloc, out, depth, opts.indent_spaces);
            }
            try out.append(alloc, '}');
        },
    }
}

/// Format `Metadata` as a JSON object string allocated with `alloc`.
pub fn formatMetadataJson(alloc: std.mem.Allocator, meta: *const Metadata): MaxMindDbError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "{\"binary_format_major_version\":");
    try appendU64(alloc, &out, @as(u64, meta.binary_format_major_version));
    try out.appendSlice(alloc, ",\"binary_format_minor_version\":");
    try appendU64(alloc, &out, @as(u64, meta.binary_format_minor_version));
    try out.appendSlice(alloc, ",\"build_epoch\":");
    try appendU64(alloc, &out, meta.build_epoch);
    try out.appendSlice(alloc, ",\"database_type\":");
    try writeJsonString(alloc, &out, meta.database_type);
    try out.appendSlice(alloc, ",\"ip_version\":");
    try appendU64(alloc, &out, @as(u64, meta.ip_version));
    try out.appendSlice(alloc, ",\"node_count\":");
    try appendU64(alloc, &out, @as(u64, meta.node_count));
    try out.appendSlice(alloc, ",\"record_size\":");
    try appendU64(alloc, &out, @as(u64, meta.record_size));

    try out.appendSlice(alloc, ",\"languages\":[");
    for (i of 0..meta.languages.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonString(alloc, &out, meta.languages[i]);
    }
    try out.appendSlice(alloc, "],\"description\":{");
    for (i of 0..meta.description.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonString(alloc, &out, meta.description[i].lang);
        try out.append(alloc, ':');
        try writeJsonString(alloc, &out, meta.description[i].text);
    }
    try out.appendSlice(alloc, "}}");
    return try out.toOwnedSlice(alloc);
}

fn writeJsonString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): MaxMindDbError!void {
    try out.append(alloc, '"');
    for (i of 0..s.len) {
        const ch = s[i];
        if (ch == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else if (ch < 0x20) {
            try out.appendSlice(alloc, "\\u00");
            try out.append(alloc, HEX_CHARS[ch >> 4]);
            try out.append(alloc, HEX_CHARS[ch & 0x0f]);
        } else {
            try out.append(alloc, ch);
        }
    }
    try out.append(alloc, '"');
}

fn writeIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), depth: usize, spaces: u8): MaxMindDbError!void {
    const count = depth * @as(usize, spaces);
    try out.appendNTimes(alloc, ' ', count);
}

fn appendU64(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: u64): MaxMindDbError!void {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch unreachable;
    try out.appendSlice(alloc, s);
}

/// Diagnostic summary of a MaxMind DB binary search tree and data section.
pub struct TreeStats {
    pub node_count: u32,
    pub record_size: u16,
    pub ip_version: u16,
    pub max_depth: u8,
    pub data_leaf_count: usize,
    pub empty_leaf_count: usize,
    pub unique_data_offsets: usize,
    pub search_tree_bytes: usize,
    pub data_section_bytes: usize,

    pub static fn zero(): TreeStats {
        return TreeStats {
            node_count: 0,
            record_size: 0,
            ip_version: 0,
            max_depth: 0,
            data_leaf_count: 0,
            empty_leaf_count: 0,
            unique_data_offsets: 0,
            search_tree_bytes: 0,
            data_section_bytes: 0,
        };
    }
}

struct WalkFrame {
    node: u32,
    depth: u8,
}

/// Walk the search tree of `reader` and compute `TreeStats` (depth, leaf counts,
/// unique data-section offsets, and section sizes).
pub fn collectTreeStats(alloc: std.mem.Allocator, reader: *const Reader): MaxMindDbError!TreeStats {
    let stats = TreeStats.zero();
    stats.node_count = reader.metadata.node_count;
    stats.record_size = reader.metadata.record_size;
    stats.ip_version = reader.metadata.ip_version;
    stats.search_tree_bytes = reader.metadata.searchTreeSize();
    stats.data_section_bytes = reader.data_section_end - reader.data_section_start;

    if (reader.metadata.node_count == 0) {
        return stats;
    }

    let seen_offsets: std.AutoHashMapUnmanaged(usize, void) = .empty;
    defer seen_offsets.deinit(alloc);

    let stack: std.ArrayList(WalkFrame) = .empty;
    defer stack.deinit(alloc);
    try stack.append(alloc, WalkFrame { node: 0, depth: 0 });

    const max_allowed_depth: u8 = if (reader.metadata.ip_version == 6) 128 else 32;

    while (stack.items.len > 0) {
        const frame = stack.pop().?;
        if (frame.depth > stats.max_depth) {
            stats.max_depth = frame.depth;
        }
        if (frame.node == reader.metadata.node_count) {
            stats.empty_leaf_count += 1;
            continue;
        }
        if (frame.node > reader.metadata.node_count) {
            stats.data_leaf_count += 1;
            const off = try reader.resolveDataPointer(frame.node);
            try seen_offsets.put(alloc, off, {});
            continue;
        }
        if (frame.depth >= max_allowed_depth) {
            return MaxMindDbError.InvalidDatabase;
        }
        const rec = try reader.readNode(frame.node);
        try stack.append(alloc, WalkFrame { node: rec.right, depth: frame.depth + 1 });
        try stack.append(alloc, WalkFrame { node: rec.left, depth: frame.depth + 1 });
    }

    stats.unique_data_offsets = seen_offsets.count();
    return stats;
}
