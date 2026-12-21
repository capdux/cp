// YAML AST to JSON converter & diagnostic formatter for yaml-ast-parser (Apache-2.0).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { YAMLNode, Kind } from "./ast.cp";
import { YAMLException } from "./mark.cp";
import { ScalarType, determineScalarType, parseYamlBoolean, parseYamlInteger, parseYamlFloat } from "./scalar_inference.cp";

pub struct JsonFormatOptions {
    pretty: bool,
    indent_spaces: usize,
    resolve_aliases: bool,
    expand_merge_keys: bool,

    pub static fn compact(): JsonFormatOptions {
        return JsonFormatOptions{
            pretty: false,
            indent_spaces: 0,
            resolve_aliases: true,
            expand_merge_keys: true,
        };
    }

    pub static fn prettyDefault(): JsonFormatOptions {
        return JsonFormatOptions{
            pretty: true,
            indent_spaces: 2,
            resolve_aliases: true,
            expand_merge_keys: true,
        };
    }
}

fn writeJsonEscapedString(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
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
        } else if (c == 0x08) {
            try out.appendSlice(allocator, "\\b");
        } else if (c == 0x0C) {
            try out.appendSlice(allocator, "\\f");
        } else if (c < 0x20) {
            const esc = try std.fmt.allocPrint(allocator, "\\u00{x:0>2}", .{ c });
            defer { unsafe { allocator.free(esc); } }
            try out.appendSlice(allocator, esc);
        } else {
            try out.append(allocator, c);
        }
    }
    try out.append(allocator, '"');
}

fn writeJsonIndent(allocator: std.mem.Allocator, out: *std.ArrayList(u8), level: usize, step: usize): !void {
    const count = level * step;
    for (k of 0..count) {
        * = k;
        try out.append(allocator, ' ');
    }
}

fn writeScalarAsJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8), node: *YAMLNode): !void {
    const st = determineScalarType(node);
    switch (st) {
        .yaml_null => try out.appendSlice(allocator, "null"),
        .yaml_bool => {
            const b = parseYamlBoolean(node.value) catch false;
            try out.appendSlice(allocator, if (b) "true" else "false");
        },
        .yaml_int => {
            const maybe_v: i64? = parseYamlInteger(node.value) catch null;
            if (v := maybe_v) {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{ v });
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            } else {
                try writeJsonEscapedString(allocator, out, node.value);
            }
        },
        .yaml_float => {
            const maybe_f: f64? = parseYamlFloat(node.value) catch null;
            if (f := maybe_f) {
                if (std.math.isNan(f) || std.math.isInf(f)) {
                    try out.appendSlice(allocator, "null");
                } else {
                    const s = try std.fmt.allocPrint(allocator, "{d}", .{ f });
                    defer { unsafe { allocator.free(s); } }
                    try out.appendSlice(allocator, s);
                }
            } else {
                try writeJsonEscapedString(allocator, out, node.value);
            }
        },
        .yaml_string => try writeJsonEscapedString(allocator, out, node.value),
    }
}

fn writeNodeAsJson(allocator: std.mem.Allocator, out: *std.ArrayList(u8), node: *YAMLNode, level: usize, opts: JsonFormatOptions): !void {
    if (node.kind == .ANCHOR_REF) {
        if (opts.resolve_aliases) {
            if (target := node.ref_value) {
                try writeNodeAsJson(allocator, out, target, level, opts);
                return;
            }
        }
        try out.appendSlice(allocator, "null");
        return;
    }

    if (node.kind == .INCLUDE_REF) {
        try writeJsonEscapedString(allocator, out, node.value);
        return;
    }

    if (node.kind == .SCALAR) {
        try writeScalarAsJson(allocator, out, node);
        return;
    }

    if (node.kind == .SEQ) {
        if (node.items.items.len == 0) {
            try out.appendSlice(allocator, "[]");
            return;
        }
        try out.append(allocator, '[');
        for (i of 0..node.items.items.len) {
            if (i > 0) try out.append(allocator, ',');
            if (opts.pretty) {
                try out.append(allocator, '\n');
                try writeJsonIndent(allocator, out, level + 1, opts.indent_spaces);
            }
            try writeNodeAsJson(allocator, out, node.items.items[i], level + 1, opts);
        }
        if (opts.pretty) {
            try out.append(allocator, '\n');
            try writeJsonIndent(allocator, out, level, opts.indent_spaces);
        }
        try out.append(allocator, ']');
        return;
    }

    if (node.kind == .MAP) {
        if (node.mappings.items.len == 0) {
            try out.appendSlice(allocator, "{}");
            return;
        }
        try out.append(allocator, '{');
        let written: usize = 0;
        for (mp of node.mappings.items) {
            const k = mp.key orelse continue;
            if (opts.expand_merge_keys && k.kind == .SCALAR && std.mem.eql(u8, k.value, "<<")) {
                if (mv := mp.map_value) {
                    const src = if (mv.kind == .ANCHOR_REF) mv.ref_value else mv;
                    if (smap := src) {
                        if (smap.kind == .MAP) {
                            for (sm of smap.mappings.items) {
                                const sk = sm.key orelse continue;
                                if (sk.kind == .SCALAR && node.getMapping(sk.value) != null) continue;
                                if (written > 0) try out.append(allocator, ',');
                                if (opts.pretty) {
                                    try out.append(allocator, '\n');
                                    try writeJsonIndent(allocator, out, level + 1, opts.indent_spaces);
                                }
                                try writeJsonEscapedString(allocator, out, sk.value);
                                try out.appendSlice(allocator, if (opts.pretty) ": " else ":");
                                if (sv := sm.map_value) {
                                    try writeNodeAsJson(allocator, out, sv, level + 1, opts);
                                } else {
                                    try out.appendSlice(allocator, "null");
                                }
                                written += 1;
                            }
                        }
                    }
                }
                continue;
            }
            if (written > 0) try out.append(allocator, ',');
            if (opts.pretty) {
                try out.append(allocator, '\n');
                try writeJsonIndent(allocator, out, level + 1, opts.indent_spaces);
            }
            try writeJsonEscapedString(allocator, out, k.value);
            try out.appendSlice(allocator, if (opts.pretty) ": " else ":");
            if (v := mp.map_value) {
                try writeNodeAsJson(allocator, out, v, level + 1, opts);
            } else {
                try out.appendSlice(allocator, "null");
            }
            written += 1;
        }
        if (opts.pretty && written > 0) {
            try out.append(allocator, '\n');
            try writeJsonIndent(allocator, out, level, opts.indent_spaces);
        }
        try out.append(allocator, '}');
        return;
    }

    try out.appendSlice(allocator, "null");
}

pub fn toJson(allocator: std.mem.Allocator, root: *YAMLNode): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try writeNodeAsJson(allocator, &out, root, 0, JsonFormatOptions.compact());
    return out.toOwnedSlice(allocator);
}

pub fn toPrettyJson(allocator: std.mem.Allocator, root: *YAMLNode, indent_spaces: usize): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const opts = JsonFormatOptions{
        pretty: true,
        indent_spaces: indent_spaces,
        resolve_aliases: true,
        expand_merge_keys: true,
    };
    try writeNodeAsJson(allocator, &out, root, 0, opts);
    return out.toOwnedSlice(allocator);
}

// Format all YAML AST errors collected across a document into a single human-readable report.
pub fn formatAstErrors(allocator: std.mem.Allocator, root: &YAMLNode, compact: bool): ![]u8 {
    let errs = std.ArrayList(YAMLException).empty;
    defer errs.deinit(allocator);
    try root.collectErrors(allocator, &errs);

    let out = OwnedBytes.init(allocator);
    for (i of 0..errs.items.len) {
        if (i > 0) try out.appendByte('\n');
        const msg = try errs.items[i].toString(allocator, compact);
        defer { unsafe { allocator.free(msg); } }
        try out.appendSlice(msg);
    }
    return out.toOwnedSlice();
}
