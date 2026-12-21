// Node.js internal/assert/assertion_error.js port for npm/assert@2.1.0
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Value, Entry, MapEntry } from "./comparisons.cp";
import { ErrorCode, errorCodeName } from "./errors.cp";

pub const DiffMode = enum { simple, full };

pub struct AssertionErrorOptions {
    msg: ([]const u8)? = null,
    actual: Value = Value.undef(),
    expected: Value = Value.undef(),
    operator: []const u8 = "==",
    diff: DiffMode = .simple,
}

pub struct AssertionError {
    name: []const u8 = "AssertionError",
    code: ErrorCode = .ERR_ASSERTION,
    actual: Value = Value.undef(),
    expected: Value = Value.undef(),
    operator: []const u8 = "==",
    generated_message: bool = false,
    msg: []u8,
    owned: bool = true,

    pub static fn init(alloc: std.mem.Allocator, opts: AssertionErrorOptions): !AssertionError {
        if (custom_msg := opts.msg) {
            const duped = try unsafe { alloc.dupe(u8, custom_msg) };
            return AssertionError {
                name: "AssertionError",
                code: .ERR_ASSERTION,
                actual: opts.actual,
                expected: opts.expected,
                operator: opts.operator,
                generated_message: false,
                msg: duped,
                owned: true,
            };
        }

        const generated = try generateMessage(alloc, opts.actual, opts.expected, opts.operator, opts.diff);
        return AssertionError {
            name: "AssertionError",
            code: .ERR_ASSERTION,
            actual: opts.actual,
            expected: opts.expected,
            operator: opts.operator,
            generated_message: true,
            msg: generated,
            owned: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            unsafe { alloc.free(_.msg); }
            _.owned = false;
        }
    }

    pub fn codeString(): []const u8 {
        return errorCodeName(_.code);
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s} [{s}]: {s}", .{
            _.name,
            errorCodeName(_.code),
            _.msg,
        });
    }
}

pub fn readableOperator(operator: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, operator, "deepStrictEqual")) return "Expected values to be strictly deep-equal:";
    if (std.mem.eql(u8, operator, "strictEqual")) return "Expected values to be strictly equal:";
    if (std.mem.eql(u8, operator, "strictEqualObject")) return "Expected \"actual\" to be reference-equal to \"expected\":";
    if (std.mem.eql(u8, operator, "deepEqual")) return "Expected values to be loosely deep-equal:";
    if (std.mem.eql(u8, operator, "equal")) return "Expected values to be loosely equal:";
    if (std.mem.eql(u8, operator, "notDeepStrictEqual")) return "Expected \"actual\" not to be strictly deep-equal to:";
    if (std.mem.eql(u8, operator, "notStrictEqual")) return "Expected \"actual\" to be strictly unequal to:";
    if (std.mem.eql(u8, operator, "notStrictEqualObject")) return "Expected \"actual\" not to be reference-equal to \"expected\":";
    if (std.mem.eql(u8, operator, "notDeepEqual")) return "Expected \"actual\" not to be loosely deep-equal to:";
    if (std.mem.eql(u8, operator, "notEqual")) return "Expected \"actual\" to be loosely unequal to:";
    if (std.mem.eql(u8, operator, "notIdentical")) return "Values have same structure but are not reference-equal:";
    return null;
}

fn appendEscapedString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '\'');
    for (ch of s) {
        switch (ch) {
            '\'' => try out.appendSlice(alloc, "\\'"),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0c => try out.appendSlice(alloc, "\\f"),
            else => {
                if (ch < 0x20) {
                    const hex = try std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{ ch });
                    defer { unsafe { alloc.free(hex); } }
                    try out.appendSlice(alloc, hex);
                } else {
                    try out.append(alloc, ch);
                }
            },
        }
    }
    try out.append(alloc, '\'');
}

fn appendIndent(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), depth: usize): !void {
    for (i of 0..depth) {
        * = i;
        try out.appendSlice(alloc, "  ");
    }
}

fn inspectValueDepth(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: Value,
    depth: usize,
    multiline: bool,
): !void {
    if (depth > 8) {
        try out.appendSlice(alloc, "[Object]");
        return;
    }
    switch (val.kind) {
        .undef => try out.appendSlice(alloc, "undefined"),
        .nil => try out.appendSlice(alloc, "null"),
        .boolean => try out.appendSlice(alloc, if (val.bool_v) "true" else "false"),
        .int_val => {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ val.int_v });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .float_val => {
            if (std.math.isNan(val.float_v)) {
                try out.appendSlice(alloc, "NaN");
            } else if (std.math.isPositiveInf(val.float_v)) {
                try out.appendSlice(alloc, "Infinity");
            } else if (std.math.isNegativeInf(val.float_v)) {
                try out.appendSlice(alloc, "-Infinity");
            } else if (val.float_v == 0.0) {
                const bits: u64 = @bitCast(val.float_v);
                if ((bits >> 63) == 1) try out.appendSlice(alloc, "-0")
                else try out.appendSlice(alloc, "0");
            } else {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ val.float_v });
                defer { unsafe { alloc.free(s); } }
                try out.appendSlice(alloc, s);
            }
        },
        .str_val => try appendEscapedString(alloc, out, val.str_v),
        .bytes_val => {
            try out.appendSlice(alloc, "Uint8Array [");
            for (i of 0..val.bytes_v.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                const b = try std.fmt.allocPrint(alloc, "{d}", .{ val.bytes_v[i] });
                defer { unsafe { alloc.free(b); } }
                try out.appendSlice(alloc, b);
            }
            try out.append(alloc, ']');
        },
        .date_val => {
            const s = try std.fmt.allocPrint(alloc, "Date({d})", .{ val.date_ms });
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        },
        .regexp_val => {
            try out.append(alloc, '/');
            try out.appendSlice(alloc, val.regexp_v.source);
            try out.append(alloc, '/');
            try out.appendSlice(alloc, val.regexp_v.flags);
        },
        .err_val => {
            try out.appendSlice(alloc, val.err_v.name);
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, val.err_v.msg);
        },
        .array_val => {
            if (val.array_v.len == 0) {
                try out.appendSlice(alloc, "[]");
                return;
            }
            try out.append(alloc, '[');
            if (multiline) try out.append(alloc, '\n');
            for (i of 0..val.array_v.len) {
                if (multiline) try appendIndent(alloc, out, depth + 1)
                else if (i > 0) try out.appendSlice(alloc, ", ");
                try inspectValueDepth(alloc, out, val.array_v[i], depth + 1, multiline);
                if (multiline) {
                    if (i + 1 < val.array_v.len) try out.append(alloc, ',');
                    try out.append(alloc, '\n');
                }
            }
            if (multiline) try appendIndent(alloc, out, depth);
            try out.append(alloc, ']');
        },
        .object_val => {
            if (val.object_v.len == 0) {
                try out.appendSlice(alloc, "{}");
                return;
            }
            try out.append(alloc, '{');
            if (multiline) try out.append(alloc, '\n')
            else try out.append(alloc, ' ');
            for (i of 0..val.object_v.len) {
                if (multiline) try appendIndent(alloc, out, depth + 1)
                else if (i > 0) try out.appendSlice(alloc, ", ");
                try out.appendSlice(alloc, val.object_v[i].key);
                try out.appendSlice(alloc, ": ");
                try inspectValueDepth(alloc, out, val.object_v[i].value, depth + 1, multiline);
                if (multiline) {
                    if (i + 1 < val.object_v.len) try out.append(alloc, ',');
                    try out.append(alloc, '\n');
                }
            }
            if (multiline) try appendIndent(alloc, out, depth)
            else try out.append(alloc, ' ');
            try out.append(alloc, '}');
        },
        .set_val => {
            try out.appendSlice(alloc, "Set {");
            if (val.set_v.len > 0) try out.append(alloc, ' ');
            for (i of 0..val.set_v.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try inspectValueDepth(alloc, out, val.set_v[i], depth + 1, false);
            }
            if (val.set_v.len > 0) try out.append(alloc, ' ');
            try out.append(alloc, '}');
        },
        .map_val => {
            try out.appendSlice(alloc, "Map {");
            if (val.map_v.len > 0) try out.append(alloc, ' ');
            for (i of 0..val.map_v.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try inspectValueDepth(alloc, out, val.map_v[i].key, depth + 1, false);
                try out.appendSlice(alloc, " => ");
                try inspectValueDepth(alloc, out, val.map_v[i].value, depth + 1, false);
            }
            if (val.map_v.len > 0) try out.append(alloc, ' ');
            try out.append(alloc, '}');
        },
    }
}

pub fn inspectValue(alloc: std.mem.Allocator, val: Value, multiline: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try inspectValueDepth(alloc, &out, val, 0, multiline);
    return try out.toOwnedSlice(alloc);
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): ![][]const u8 {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer lines.deinit(alloc);
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line := it.next()) {
        try lines.append(alloc, line);
    }
    return try lines.toOwnedSlice(alloc);
}

pub fn createErrDiff(
    alloc: std.mem.Allocator,
    actual: Value,
    expected: Value,
    operator: []const u8,
    diff_mode: DiffMode,
): ![]u8 {
    const actual_str = try inspectValue(alloc, actual, true);
    defer { unsafe { alloc.free(actual_str); } }
    const expected_str = try inspectValue(alloc, expected, true);
    defer { unsafe { alloc.free(expected_str); } }

    const actual_lines = try splitLines(alloc, actual_str);
    defer { unsafe { alloc.free(actual_lines); } }
    const expected_lines = try splitLines(alloc, expected_str);
    defer { unsafe { alloc.free(expected_lines); } }

    const header = readableOperator(operator) ?? "Expected values to be equal:";
    let out = OwnedBytes.init(alloc);

    try out.appendSlice(header);
    try out.appendSlice("\n+ actual - expected\n\n");

    const max_lines: usize = if (diff_mode == .full) 200 else 30;
    const total = @max(actual_lines.len, expected_lines.len);
    let emitted: usize = 0;
    let skipped: usize = 0;

    for (i of 0..total) {
        const has_a = i < actual_lines.len;
        const has_e = i < expected_lines.len;
        if (has_a && has_e && std.mem.eql(u8, actual_lines[i], expected_lines[i])) {
            if (emitted < max_lines) {
                try out.appendSlice("  ");
                try out.appendSlice(actual_lines[i]);
                try out.appendByte('\n');
                emitted += 1;
            } else {
                skipped += 1;
            }
        } else {
            if (has_a) {
                if (emitted < max_lines) {
                    try out.appendSlice("+ ");
                    try out.appendSlice(actual_lines[i]);
                    try out.appendByte('\n');
                    emitted += 1;
                } else {
                    skipped += 1;
                }
            }
            if (has_e) {
                if (emitted < max_lines) {
                    try out.appendSlice("- ");
                    try out.appendSlice(expected_lines[i]);
                    try out.appendByte('\n');
                    emitted += 1;
                } else {
                    skipped += 1;
                }
            }
        }
    }

    if (skipped > 0) {
        const tail = try std.fmt.allocPrint(alloc, "... ({d} more lines)\n", .{ skipped });
        defer { unsafe { alloc.free(tail); } }
        try out.appendSlice(tail);
    }

    return try out.toOwnedSlice();
}

fn truncateStr(s: []const u8, max_len: usize): []const u8 {
    if (s.len <= max_len) return s;
    return s[0..max_len];
}

pub fn generateMessage(
    alloc: std.mem.Allocator,
    actual: Value,
    expected: Value,
    operator: []const u8,
    diff_mode: DiffMode,
): ![]u8 {
    if (std.mem.eql(u8, operator, "deepStrictEqual") || std.mem.eql(u8, operator, "deepEqual")) {
        return createErrDiff(alloc, actual, expected, operator, diff_mode);
    }

    if (std.mem.eql(u8, operator, "notDeepStrictEqual") || std.mem.eql(u8, operator, "notDeepEqual")) {
        const base = readableOperator(operator) ?? "Expected values not to be deep-equal:";
        const act_s = try inspectValue(alloc, actual, true);
        defer { unsafe { alloc.free(act_s); } }
        return std.fmt.allocPrint(alloc, "{s}\n\n{s}\n", .{ base, act_s });
    }

    if (std.mem.eql(u8, operator, "strictEqual") || std.mem.eql(u8, operator, "equal")) {
        if (!actual.isPrimitive() || !expected.isPrimitive()) {
            return createErrDiff(alloc, actual, expected, operator, diff_mode);
        }
        const base = readableOperator(operator) ?? "Expected values to be equal:";
        const a_s = try inspectValue(alloc, actual, false);
        defer { unsafe { alloc.free(a_s); } }
        const e_s = try inspectValue(alloc, expected, false);
        defer { unsafe { alloc.free(e_s); } }
        const op_sym = if (std.mem.eql(u8, operator, "strictEqual")) "!==" else "!=";
        return std.fmt.allocPrint(alloc, "{s}\n\n{s} {s} {s}\n", .{ base, a_s, op_sym, e_s });
    }

    if (std.mem.eql(u8, operator, "notStrictEqual") || std.mem.eql(u8, operator, "notEqual")) {
        const base = readableOperator(operator) ?? "Expected values to be unequal:";
        const a_s = try inspectValue(alloc, actual, false);
        defer { unsafe { alloc.free(a_s); } }
        return std.fmt.allocPrint(alloc, "{s}\n\n{s}\n", .{ base, a_s });
    }

    if (std.mem.eql(u8, operator, "match")) {
        const a_s = try inspectValue(alloc, actual, false);
        defer { unsafe { alloc.free(a_s); } }
        const e_s = try inspectValue(alloc, expected, false);
        defer { unsafe { alloc.free(e_s); } }
        return std.fmt.allocPrint(alloc, "The input did not match the regular expression {s}. Input:\n\n{s}\n", .{ e_s, a_s });
    }

    if (std.mem.eql(u8, operator, "doesNotMatch")) {
        const a_s = try inspectValue(alloc, actual, false);
        defer { unsafe { alloc.free(a_s); } }
        const e_s = try inspectValue(alloc, expected, false);
        defer { unsafe { alloc.free(e_s); } }
        return std.fmt.allocPrint(alloc, "The input was expected to not match the regular expression {s}. Input:\n\n{s}\n", .{ e_s, a_s });
    }

    const a_short = try inspectValue(alloc, actual, false);
    defer { unsafe { alloc.free(a_short); } }
    const e_short = try inspectValue(alloc, expected, false);
    defer { unsafe { alloc.free(e_short); } }
    return std.fmt.allocPrint(alloc, "{s} {s} {s}", .{
        truncateStr(a_short, 128),
        operator,
        truncateStr(e_short, 128),
    });
}
