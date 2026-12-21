// YAML 1.2 AST dumper/serializer, ported from yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { YAMLNode, Kind } from "./ast.cp";
import { isYamlNullStr, isYamlTrueStr, isYamlFalseStr } from "./scalar_inference.cp";

pub struct DumpOptions {
    indent: usize,
    flow_level: i32,
    line_width: usize,
    no_refs: bool,
    condense_flow: bool,
    sort_keys: bool,

    pub static fn defaults(): DumpOptions {
        return DumpOptions{
            indent: 2,
            flow_level: -1,
            line_width: 80,
            no_refs: false,
            condense_flow: false,
            sort_keys: false,
        };
    }
}

pub enum ScalarStyle {
    plain,
    single_quoted,
    double_quoted,
    literal,
    folded,
}

fn isPrintableAscii(c: u8): bool {
    return (c >= 0x20 && c <= 0x7E) || c == '\t';
}

fn isPlainSafeFirst(c: u8): bool {
    return c != 0 && c != ' ' && c != '\t' && c != '-' && c != '?' && c != ':' &&
        c != ',' && c != '[' && c != ']' && c != '{' && c != '}' && c != '#' &&
        c != '&' && c != '*' && c != '!' && c != '|' && c != '>' && c != '\'' &&
        c != '"' && c != '%' && c != '@' && c != '`';
}

fn isPlainSafe(s: []const u8, in_flow: bool): bool {
    if (s.len == 0) return false;
    if (!isPlainSafeFirst(s[0])) return false;
    if (s[s.len - 1] == ' ' || s[s.len - 1] == '\t' || s[s.len - 1] == ':') return false;
    if (isYamlNullStr(s) || isYamlTrueStr(s) || isYamlFalseStr(s)) return false;

    for (i of 0..s.len) {
        const c = s[i];
        if (!isPrintableAscii(c) || c == '\n' || c == '\r') return false;
        if (in_flow && (c == ',' || c == '[' || c == ']' || c == '{' || c == '}')) return false;
        if (c == ':' && i + 1 < s.len && (s[i + 1] == ' ' || s[i + 1] == '\t')) return false;
        if (c == '#' && i > 0 && (s[i - 1] == ' ' || s[i - 1] == '\t')) return false;
    }
    return true;
}

fn needsDoubleQuotes(s: []const u8): bool {
    for (c of s) {
        if (c < 0x20 && c != '\n' && c != '\t') return true;
        if (c == 0x7F) return true;
    }
    return false;
}

pub fn chooseScalarStyle(node: &YAMLNode, in_flow: bool): ScalarStyle {
    const s = node.value;
    if (node.double_quoted) return .double_quoted;
    if (node.single_quoted) return .single_quoted;
    if (s.len == 0) return .single_quoted;
    if (needsDoubleQuotes(s)) return .double_quoted;
    if (!in_flow && std.mem.indexOfScalar(u8, s, '\n') != null) return .literal;
    if (isPlainSafe(s, in_flow)) return .plain;
    if (std.mem.indexOfScalar(u8, s, '\'') == null && std.mem.indexOfScalar(u8, s, '\n') == null) {
        return .single_quoted;
    }
    return .double_quoted;
}

fn appendIndent(allocator: std.mem.Allocator, out: *std.ArrayList(u8), level: usize, indent_step: usize): !void {
    const spaces = level * indent_step;
    for (k of 0..spaces) {
        * = k;
        try out.append(allocator, ' ');
    }
}

fn writeSingleQuoted(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '\'');
    for (c of s) {
        if (c == '\'') {
            try out.appendSlice(allocator, "''");
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '\'');
}

fn writeDoubleQuoted(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (c of s) {
        if (c == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (c == 0) {
            try out.appendSlice(allocator, "\\0");
        } else if (c < 0x20 || c == 0x7F) {
            const hex_esc = try std.fmt.allocPrint(allocator, "\\x{x:0>2}", .{ c });
            defer { unsafe { allocator.free(hex_esc); } }
            try out.appendSlice(allocator, hex_esc);
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
}

fn writeLiteralBlock(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8, level: usize, indent_step: usize): !void {
    const ends_nl = s.len > 0 && s[s.len - 1] == '\n';
    if (ends_nl) {
        try out.appendSlice(allocator, "|\n");
    } else {
        try out.appendSlice(allocator, "|-\n");
    }
    const content = if (ends_nl) s[0..(s.len - 1)] else s;
    let it = std.mem.splitScalar(u8, content, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try out.append(allocator, '\n');
        first = false;
        if (line.len > 0) {
            try appendIndent(allocator, out, level + 1, indent_step);
            try out.appendSlice(allocator, line);
        }
    }
}

fn writeScalar(allocator: std.mem.Allocator, out: *std.ArrayList(u8), node: &YAMLNode, level: usize, opts: DumpOptions, in_flow: bool): !void {
    const style = chooseScalarStyle(node, in_flow);
    switch (style) {
        .plain => try out.appendSlice(allocator, node.value),
        .single_quoted => try writeSingleQuoted(allocator, out, node.value),
        .double_quoted => try writeDoubleQuoted(allocator, out, node.value),
        .literal, .folded => try writeLiteralBlock(allocator, out, node.value, level, opts.indent),
    }
}

fn writeNode(allocator: std.mem.Allocator, out: *std.ArrayList(u8), node: &YAMLNode, level: usize, opts: DumpOptions, in_flow: bool): !void {
    if (node.kind == .ANCHOR_REF) {
        try out.append(allocator, '*');
        try out.appendSlice(allocator, node.references_anchor);
        return;
    }
    if (node.kind == .INCLUDE_REF) {
        try out.appendSlice(allocator, "!include ");
        try out.appendSlice(allocator, node.value);
        return;
    }

    if (!opts.no_refs) {
        if (aid := node.anchor_id) {
            try out.append(allocator, '&');
            try out.appendSlice(allocator, aid);
            try out.append(allocator, ' ');
        }
    }
    if (tag := node.tag) {
        try out.appendSlice(allocator, tag);
        try out.append(allocator, ' ');
    }

    const use_flow = in_flow || (opts.flow_level >= 0 && i32(level) >= opts.flow_level);

    if (node.kind == .SCALAR) {
        try writeScalar(allocator, out, node, level, opts, use_flow);
        return;
    }

    if (node.kind == .SEQ) {
        if (node.items.items.len == 0) {
            try out.appendSlice(allocator, "[]");
            return;
        }
        if (use_flow) {
            try out.append(allocator, '[');
            for (i of 0..node.items.items.len) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                try writeNode(allocator, out, node.items.items[i], level + 1, opts, true);
            }
            try out.append(allocator, ']');
        } else {
            for (i of 0..node.items.items.len) {
                if (i > 0) {
                    try out.append(allocator, '\n');
                    try appendIndent(allocator, out, level, opts.indent);
                }
                const item = node.items.items[i];
                if ((item.kind == .MAP && item.mappings.items.len > 0) || (item.kind == .SEQ && item.items.items.len > 0)) {
                    try out.appendSlice(allocator, "-\n");
                    try appendIndent(allocator, out, level + 1, opts.indent);
                    try writeNode(allocator, out, item, level + 1, opts, false);
                } else {
                    try out.appendSlice(allocator, "- ");
                    try writeNode(allocator, out, item, level + 1, opts, false);
                }
            }
        }
        return;
    }

    if (node.kind == .MAP) {
        if (node.mappings.items.len == 0) {
            try out.appendSlice(allocator, "{}");
            return;
        }
        // Build index order (optionally sorted by key)
        let order = try unsafe { allocator.alloc(usize, node.mappings.items.len) };
        defer { unsafe { allocator.free(order); } }
        for (i of 0..order.len) order[i] = i;
        if (opts.sort_keys && order.len > 1) {
            for (i of 0..order.len) {
                for (j of (i + 1)..order.len) {
                    const ka = node.mappings.items[order[i]].key;
                    const kb = node.mappings.items[order[j]].key;
                    const sa: []const u8 = if (ka != null) ka.?.value else "";
                    const sb: []const u8 = if (kb != null) kb.?.value else "";
                    if (std.mem.order(u8, sa, sb) == .gt) {
                        const tmp = order[i];
                        order[i] = order[j];
                        order[j] = tmp;
                    }
                }
            }
        }

        if (use_flow) {
            try out.append(allocator, '{');
            for (idx_pos of 0..order.len) {
                if (idx_pos > 0) try out.appendSlice(allocator, ", ");
                const mp = node.mappings.items[order[idx_pos]];
                if (k := mp.key) try writeNode(allocator, out, k, level + 1, opts, true);
                try out.appendSlice(allocator, if (opts.condense_flow) ":" else ": ");
                if (v := mp.map_value) try writeNode(allocator, out, v, level + 1, opts, true) else try out.appendSlice(allocator, "null");
            }
            try out.append(allocator, '}');
        } else {
            for (idx_pos of 0..order.len) {
                if (idx_pos > 0) {
                    try out.append(allocator, '\n');
                    try appendIndent(allocator, out, level, opts.indent);
                }
                const mp = node.mappings.items[order[idx_pos]];
                if (k := mp.key) {
                    try writeNode(allocator, out, k, level, opts, false);
                }
                if (v := mp.map_value) {
                    if ((v.kind == .MAP && v.mappings.items.len > 0) || (v.kind == .SEQ && v.items.items.len > 0)) {
                        try out.appendSlice(allocator, ":\n");
                        try appendIndent(allocator, out, level + 1, opts.indent);
                        try writeNode(allocator, out, v, level + 1, opts, false);
                    } else {
                        try out.appendSlice(allocator, ": ");
                        try writeNode(allocator, out, v, level + 1, opts, false);
                    }
                } else {
                    try out.appendSlice(allocator, ": null");
                }
            }
        }
        return;
    }
}

pub fn dump(allocator: std.mem.Allocator, node: &YAMLNode, opts: DumpOptions): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try writeNode(allocator, &out, node, 0, opts, false);
    if (out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
        try out.append(allocator, '\n');
    }
    return out.toOwnedSlice(allocator);
}

pub fn safeDump(allocator: std.mem.Allocator, node: &YAMLNode, opts: DumpOptions): ![]u8 {
    return dump(allocator, node, opts);
}
