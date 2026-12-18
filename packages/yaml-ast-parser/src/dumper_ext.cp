// Extended YAML 1.2 dumper utilities: line folding, int/float/timestamp/binary formatters,
// and multi-document stream dumping, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { YAMLNode } from "./ast.cp";
import { YamlTimestamp, encodeBase64 } from "./types.cp";
import { DumpOptions, dump } from "./dumper.cp";

pub enum IntFormatStyle {
    binary,
    octal,
    decimal,
    hexadecimal,
}

pub enum FloatFormatStyle {
    lowercase,
    uppercase,
    camelcase,
}

pub fn formatIntInStyle(allocator: std.mem.Allocator, val: i64, style: IntFormatStyle): ![]u8 {
    const neg = val < 0;
    const abs_val: u64 = if (neg) u64(-val) else u64(val);
    const prefix: []const u8 = if (neg) "-" else "";
    return switch (style) {
        .binary => try std.fmt.allocPrint(allocator, "{s}0b{b}", .{ prefix, abs_val }),
        .octal => try std.fmt.allocPrint(allocator, "{s}0o{o}", .{ prefix, abs_val }),
        .decimal => try std.fmt.allocPrint(allocator, "{d}", .{ val }),
        .hexadecimal => try std.fmt.allocPrint(allocator, "{s}0x{X}", .{ prefix, abs_val }),
    };
}

pub fn formatFloatInStyle(allocator: std.mem.Allocator, val: f64, style: FloatFormatStyle): ![]u8 {
    if (std.math.isNan(val)) {
        return switch (style) {
            .lowercase => allocator.dupe(u8, ".nan"),
            .uppercase => allocator.dupe(u8, ".NAN"),
            .camelcase => allocator.dupe(u8, ".NaN"),
        };
    }
    if (std.math.isInf(val)) {
        const neg = val < 0.0;
        return switch (style) {
            .lowercase => allocator.dupe(u8, if (neg) "-.inf" else ".inf"),
            .uppercase => allocator.dupe(u8, if (neg) "-.INF" else ".INF"),
            .camelcase => allocator.dupe(u8, if (neg) "-.Inf" else ".Inf"),
        };
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{ val });
}

pub fn formatTimestampIso(allocator: std.mem.Allocator, ts: YamlTimestamp): ![]u8 {
    if (!ts.has_time) {
        return try std.fmt.allocPrint(allocator, "{d:0>4}-{d:0>2}-{d:0>2}", .{ ts.year, ts.month, ts.day });
    }
    if (ts.millisecond > 0) {
        if (ts.tz_offset_minutes == 0) {
            return try std.fmt.allocPrint(
                allocator,
                "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
                .{ @as(u32, @intCast(ts.year)), ts.month, ts.day, ts.hour, ts.minute, ts.second, ts.millisecond },
            );
        }
        const sign: u8 = if (ts.tz_offset_minutes < 0) '-' else '+';
        const abs_tz: u32 = u32(if (ts.tz_offset_minutes < 0) -ts.tz_offset_minutes else ts.tz_offset_minutes);
        return try std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}{c}{d:0>2}:{d:0>2}",
            .{ @as(u32, @intCast(ts.year)), ts.month, ts.day, ts.hour, ts.minute, ts.second, ts.millisecond, sign, abs_tz / 60, abs_tz % 60 },
        );
    }
    if (ts.tz_offset_minutes == 0) {
        return try std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z",
            .{ @as(u32, @intCast(ts.year)), ts.month, ts.day, ts.hour, ts.minute, ts.second },
        );
    }
    const sign: u8 = if (ts.tz_offset_minutes < 0) '-' else '+';
    const abs_tz: u32 = u32(if (ts.tz_offset_minutes < 0) -ts.tz_offset_minutes else ts.tz_offset_minutes);
    return try std.fmt.allocPrint(
        allocator,
        "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}{c}{d:0>2}:{d:0>2}",
        .{ @as(u32, @intCast(ts.year)), ts.month, ts.day, ts.hour, ts.minute, ts.second, sign, abs_tz / 60, abs_tz % 60 },
    );
}

// Encode binary bytes as YAML base64 wrapped at `col_width` (standard 76 chars per line).
pub fn formatBinaryWrapped(allocator: std.mem.Allocator, bytes: []const u8, col_width: usize): ![]u8 {
    const raw = try encodeBase64(allocator, bytes);
    defer allocator.free(raw);
    if (col_width == 0 || raw.len <= col_width) return allocator.dupe(u8, raw);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos < raw.len) {
        if (pos > 0) try out.append(allocator, '\n');
        const end = if (pos + col_width < raw.len) (pos + col_width) else raw.len;
        try out.appendSlice(allocator, raw[pos..end]);
        pos = end;
    }
    return out.toOwnedSlice(allocator);
}

// Fold a single long line at whitespace boundaries to stay within `width` columns.
pub fn foldLine(allocator: std.mem.Allocator, line: []const u8, width: usize): ![]u8 {
    if (width == 0 || line.len <= width) return allocator.dupe(u8, line);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let last_space: usize? = null;
    let i: usize = 0;
    while (i < line.len) : (i += 1) {
        if (line[i] == ' ') last_space = i;
        if (i - start >= width) {
            if (sp := last_space) {
                if (sp > start) {
                    try out.appendSlice(allocator, line[start..sp]);
                    try out.append(allocator, '\n');
                    start = sp + 1;
                    last_space = null;
                    continue;
                }
            }
        }
    }
    if (start < line.len) {
        try out.appendSlice(allocator, line[start..line.len]);
    }
    return out.toOwnedSlice(allocator);
}

// Indent every non-empty line in `text` by `spaces` space characters.
pub fn indentBlock(allocator: std.mem.Allocator, text: []const u8, spaces: usize): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try out.append(allocator, '\n');
        first = false;
        if (line.len > 0) {
            for (k of 0..spaces) {
                * = k;
                try out.append(allocator, ' ');
            }
            try out.appendSlice(allocator, line);
        }
    }
    return out.toOwnedSlice(allocator);
}

// Dump multiple YAML documents separated by `---` markers.
pub fn dumpDocuments(allocator: std.mem.Allocator, docs: []const *YAMLNode, opts: DumpOptions): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..docs.len) {
        if (i > 0) try out.appendSlice(allocator, "---\n");
        const doc_str = try dump(allocator, docs[i], opts);
        defer allocator.free(doc_str);
        try out.appendSlice(allocator, doc_str);
    }
    return out.toOwnedSlice(allocator);
}
