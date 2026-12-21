import { isAlnum, strEq } from "cap:ascii";
import { SchemaType, SchemaFormat, SchemaNode, RefResolver } from "./schema.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct StandaloneOptions {
    pub function_name: []const u8 = "stringify",
    pub emit_header: bool = true,
    pub emit_helpers: bool = true,
    pub max_depth: usize = 16,
}

pub fn sanitizeIdentifier(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (i of 0..raw.len) {
        const ui: usize = @intCast(i);
        const c = raw[ui];
        if (isAlnum(c) or c == '_') {
            if (ui == 0 and c >= '0' and c <= '9') try out.appendByte('_');
            try out.appendByte(c);
        } else {
            try out.appendByte('_');
        }
    }
    if (out.items.len == 0) try out.appendSlice("prop");
    return out.toOwnedSlice();
}

pub fn escapeCodeString(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            else => try out.appendByte(c),
        }
    }
    try out.appendByte('"');
    return out.toOwnedSlice();
}

fn writeIndent(alloc: std.mem.Allocator, out: *std.ArrayList(u8), level: usize): !void {
    let k: usize = 0;
    while (k < level) {
        try out.appendSlice(alloc, "  ");
        k += 1;
    }
}

fn emitScalarExpr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), schema: *const SchemaNode, expr: []const u8, indent: usize): !void {
    try writeIndent(alloc, out, indent);
    if (schema.nullable) {
        const chk = try std.fmt.allocPrint(alloc, "if ({s} === null) {{ json += 'null'; }} else ", .{expr});
        defer { unsafe { alloc.free(chk); } }
        try out.appendSlice(alloc, chk);
    }
    switch (schema.kind) {
        .null_type => try out.appendSlice(alloc, "json += 'null';\n"),
        .boolean_type => {
            const ln = try std.fmt.allocPrint(alloc, "json += asBoolean({s});\n", .{expr});
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
        },
        .integer_type => {
            const ln = try std.fmt.allocPrint(alloc, "json += asInteger({s});\n", .{expr});
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
        },
        .number_type => {
            const ln = try std.fmt.allocPrint(alloc, "json += asNumber({s});\n", .{expr});
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
        },
        .string_type => {
            const fn_name = switch (schema.format) {
                .date_time => "asDateTime",
                .date => "asDate",
                .time => "asTime",
                .unsafe_str => "asUnsafeString",
                else => "asString",
            };
            const ln = try std.fmt.allocPrint(alloc, "json += {s}({s});\n", .{ fn_name, expr });
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
        },
        else => {
            const ln = try std.fmt.allocPrint(alloc, "json += JSON.stringify({s});\n", .{expr});
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
        },
    }
}

fn emitNodeBody(alloc: std.mem.Allocator, out: *std.ArrayList(u8), schema: *const SchemaNode, resolver: RefResolver, expr: []const u8, indent: usize, depth: usize, max_depth: usize): !void {
    if (depth > max_depth) {
        try writeIndent(alloc, out, indent);
        const ln = try std.fmt.allocPrint(alloc, "json += JSON.stringify({s});\n", .{expr});
        defer { unsafe { alloc.free(ln); } }
        try out.appendSlice(alloc, ln);
        return;
    }

    if (schema.ref.len > 0) {
        const target = resolver.resolve(schema.ref) orelse {
            try writeIndent(alloc, out, indent);
            const ln = try std.fmt.allocPrint(alloc, "json += JSON.stringify({s});\n", .{expr});
            defer { unsafe { alloc.free(ln); } }
            try out.appendSlice(alloc, ln);
            return;
        };
        try emitNodeBody(alloc, out, target, resolver, expr, indent, depth + 1, max_depth);
        return;
    }

    if (schema.kind == SchemaType.object_type) {
        try writeIndent(alloc, out, indent);
        try out.appendSlice(alloc, "json += '{';\n");
        try writeIndent(alloc, out, indent);
        const comma_var = try std.fmt.allocPrint(alloc, "let addComma{d} = false;\n", .{depth});
        defer { unsafe { alloc.free(comma_var); } }
        try out.appendSlice(alloc, comma_var);

        for (p of schema.properties) {
            const escaped_key = try escapeCodeString(alloc, p.name);
            defer { unsafe { alloc.free(escaped_key); } }
            const prop_expr = try std.fmt.allocPrint(alloc, "{s}[{s}]", .{ expr, escaped_key });
            defer { unsafe { alloc.free(prop_expr); } }

            try writeIndent(alloc, out, indent);
            const cond = try std.fmt.allocPrint(alloc, "if ({s} !== undefined) {{\n", .{prop_expr});
            defer { unsafe { alloc.free(cond); } }
            try out.appendSlice(alloc, cond);

            try writeIndent(alloc, out, indent + 1);
            const cstmt = try std.fmt.allocPrint(alloc, "if (addComma{d}) json += ','; else addComma{d} = true;\n", .{ depth, depth });
            defer { unsafe { alloc.free(cstmt); } }
            try out.appendSlice(alloc, cstmt);

            try writeIndent(alloc, out, indent + 1);
            const key_emit = try std.fmt.allocPrint(alloc, "json += '{s}:';\n", .{escaped_key});
            defer { unsafe { alloc.free(key_emit); } }
            try out.appendSlice(alloc, key_emit);

            try emitNodeBody(alloc, out, p.schema, resolver, prop_expr, indent + 1, depth + 1, max_depth);

            if (schema.isRequired(p.name)) {
                try writeIndent(alloc, out, indent);
                const err_branch = try std.fmt.allocPrint(alloc, "}} else {{ throw new Error('\"{s}\" is required!'); }}\n", .{p.name});
                defer { unsafe { alloc.free(err_branch); } }
                try out.appendSlice(alloc, err_branch);
            } else {
                try writeIndent(alloc, out, indent);
                try out.appendSlice(alloc, "}\n");
            }
        }
        try writeIndent(alloc, out, indent);
        try out.appendSlice(alloc, "json += '}';\n");
        return;
    }

    if (schema.kind == SchemaType.array_type) {
        try writeIndent(alloc, out, indent);
        try out.appendSlice(alloc, "json += '[';\n");
        const idx_var = try std.fmt.allocPrint(alloc, "i{d}", .{depth});
        defer { unsafe { alloc.free(idx_var); } }
        try writeIndent(alloc, out, indent);
        const loop_hdr = try std.fmt.allocPrint(alloc, "for (let {s} = 0; {s} < {s}.length; {s}++) {{\n", .{ idx_var, idx_var, expr, idx_var });
        defer { unsafe { alloc.free(loop_hdr); } }
        try out.appendSlice(alloc, loop_hdr);

        try writeIndent(alloc, out, indent + 1);
        const sep = try std.fmt.allocPrint(alloc, "if ({s} > 0) json += ',';\n", .{idx_var});
        defer { unsafe { alloc.free(sep); } }
        try out.appendSlice(alloc, sep);

        const elem_expr = try std.fmt.allocPrint(alloc, "{s}[{s}]", .{ expr, idx_var });
        defer { unsafe { alloc.free(elem_expr); } }
        if (schema.items != null) {
            try emitNodeBody(alloc, out, schema.items.?, resolver, elem_expr, indent + 1, depth + 1, max_depth);
        } else {
            try writeIndent(alloc, out, indent + 1);
            const g = try std.fmt.allocPrint(alloc, "json += JSON.stringify({s});\n", .{elem_expr});
            defer { unsafe { alloc.free(g); } }
            try out.appendSlice(alloc, g);
        }

        try writeIndent(alloc, out, indent);
        try out.appendSlice(alloc, "}\n");
        try writeIndent(alloc, out, indent);
        try out.appendSlice(alloc, "json += ']';\n");
        return;
    }

    try emitScalarExpr(alloc, out, schema, expr, indent);
}

pub fn buildStandaloneModule(alloc: std.mem.Allocator, root: *const SchemaNode, resolver: RefResolver, opts: StandaloneOptions): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    if (opts.emit_header) {
        try out.appendSlice(alloc, "// Generated by fast-json-stringify@7.4.1 standalone compiler\n");
        try out.appendSlice(alloc, "'use strict';\n");
    }
    if (opts.emit_helpers) {
        try out.appendSlice(alloc, "function asBoolean(v) { return v ? 'true' : 'false'; }\n");
        try out.appendSlice(alloc, "function asInteger(v) { return '' + Math.trunc(v); }\n");
        try out.appendSlice(alloc, "function asNumber(v) { return Number.isFinite(v) ? '' + v : 'null'; }\n");
        try out.appendSlice(alloc, "function asString(v) { return JSON.stringify('' + v); }\n");
        try out.appendSlice(alloc, "function asUnsafeString(v) { return '\"' + v + '\"'; }\n");
        try out.appendSlice(alloc, "function asDateTime(v) { return '\"' + (v instanceof Date ? v.toISOString() : v) + '\"'; }\n");
        try out.appendSlice(alloc, "function asDate(v) { return asDateTime(v).slice(0, 11) + '\"'; }\n");
        try out.appendSlice(alloc, "function asTime(v) { return '\"' + (v instanceof Date ? v.toISOString().slice(11) : v) + '\"'; }\n");
    }
    const fn_name = try sanitizeIdentifier(alloc, opts.function_name);
    defer { unsafe { alloc.free(fn_name); } }
    const fn_hdr = try std.fmt.allocPrint(alloc, "function {s}(input) {{\n  let json = '';\n", .{fn_name});
    defer { unsafe { alloc.free(fn_hdr); } }
    try out.appendSlice(alloc, fn_hdr);

    try emitNodeBody(alloc, &out, root, resolver, "input", 1, 0, opts.max_depth);

    try out.appendSlice(alloc, "  return json;\n}\n");
    const exp = try std.fmt.allocPrint(alloc, "module.exports = {s};\n", .{fn_name});
    defer { unsafe { alloc.free(exp); } }
    try out.appendSlice(alloc, exp);
    return out.toOwnedSlice(alloc);
}
