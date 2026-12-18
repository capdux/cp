// JSONPath-Plus expression parser, path formatter, and RFC 6901 JSON Pointer converter.
// Mirrors `toPathArray`, `toPathString`, `toPointer`, and `fromPointer` from `src/jsonpath.js`.
const std = @import("std");

pub const PathParseError = error {
    InvalidPath,
    UnclosedBracket,
    InvalidSlice,
    OutOfMemory,
};

/// A single parsed step in a JSONPath-Plus expression.
pub const PathStep = union(enum) {
    root,
    recursive_descent,
    wildcard,
    parent,
    property_name,
    child: []const u8,
    union_step: []const UnionItem,
    slice: SliceSpec,
    filter: []const u8,
    script: []const u8,
    type_selector: TypeSelectorKind,
};

pub const UnionItem = union(enum) {
    property: []const u8,
    index: i64,
    slice: SliceSpec,
    wildcard,
};

pub struct SliceSpec {
    pub start: i64? = null,
    pub end: i64? = null,
    pub step: i64 = 1,
}

pub const TypeSelectorKind = enum {
    scalar,
    boolean_type,
    string_type,
    number_type,
    integer_type,
    object_type,
    array_type,
    null_type,
    other_type,

    pub static fn parseKind(name: []const u8): TypeSelectorKind? {
        if (std.mem.eql(u8, name, "scalar")) return .scalar;
        if (std.mem.eql(u8, name, "boolean")) return .boolean_type;
        if (std.mem.eql(u8, name, "string")) return .string_type;
        if (std.mem.eql(u8, name, "number")) return .number_type;
        if (std.mem.eql(u8, name, "integer")) return .integer_type;
        if (std.mem.eql(u8, name, "object")) return .object_type;
        if (std.mem.eql(u8, name, "array")) return .array_type;
        if (std.mem.eql(u8, name, "null")) return .null_type;
        if (std.mem.eql(u8, name, "other")) return .other_type;
        return null;
    }

    pub fn matchesValue(jv: std.json.Value): bool {
        return switch (_) {
            .scalar => switch (jv) {
                .null, .bool, .integer, .float, .number_string, .string => true,
                .array, .object => false,
            },
            .boolean_type => jv == .bool,
            .string_type => jv == .string,
            .number_type => jv == .integer or jv == .float or jv == .number_string,
            .integer_type => switch (jv) {
                .integer => true,
                .float => |f| std.math.isFinite(f) and f == @trunc(f),
                else => false,
            },
            .object_type => jv == .object,
            .array_type => jv == .array,
            .null_type => jv == .null,
            .other_type => false,
        };
    }
};

fn parseSliceSpec(raw: []const u8): !SliceSpec {
    let parts: [3][]const u8 = ["", "", ""];
    let count: usize = 0;
    let start: usize = 0;
    for (i of 0..raw.len) {
        if (raw[i] == ':') {
            if (count >= 2) return PathParseError.InvalidSlice;
            parts[count] = std.mem.trim(u8, raw[start..i], " \t");
            count += 1;
            start = i + 1;
        }
    }
    parts[count] = std.mem.trim(u8, raw[start..], " \t");
    count += 1;

    let spec = SliceSpec {};
    if (parts[0].len > 0) {
        spec.start = std.fmt.parseInt(i64, parts[0], 10) catch return PathParseError.InvalidSlice;
    }
    if (count >= 2 and parts[1].len > 0) {
        spec.end = std.fmt.parseInt(i64, parts[1], 10) catch return PathParseError.InvalidSlice;
    }
    if (count >= 3 and parts[2].len > 0) {
        spec.step = std.fmt.parseInt(i64, parts[2], 10) catch return PathParseError.InvalidSlice;
    }
    return spec;
}

fn unquoteKey(arena: std.mem.Allocator, raw: []const u8): ![]const u8 {
    if (raw.len >= 2 and ((raw[0] == '\'' and raw[raw.len - 1] == '\'') or (raw[0] == '"' and raw[raw.len - 1] == '"'))) {
        const inner = raw[1..(raw.len - 1)];
        if (std.mem.indexOfScalar(u8, inner, '\\') == null) return try arena.dupe(u8, inner);
        let out: std.ArrayListUnmanaged(u8) = .empty;
        let i: usize = 0;
        while (i < inner.len) {
            if (inner[i] == '\\' and i + 1 < inner.len) {
                try out.append(arena, inner[i + 1]);
                i += 2;
            } else {
                try out.append(arena, inner[i]);
                i += 1;
            }
        }
        return try out.toOwnedSlice(arena);
    }
    return try arena.dupe(u8, raw);
}

fn findMatchingClose(s: []const u8, open_pos: usize, open_ch: u8, close_ch: u8): usize? {
    let depth: usize = 0;
    let quote: u8 = 0;
    let i = open_pos;
    while (i < s.len) {
        const c = s[i];
        if (quote != 0) {
            if (c == '\\' and i + 1 < s.len) { i += 2; continue; }
            if (c == quote) quote = 0;
        } else if (c == '\'' or c == '"') {
            quote = c;
        } else if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn splitTopLevelCommas(arena: std.mem.Allocator, raw: []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    let start: usize = 0;
    let quote: u8 = 0;
    let paren: usize = 0;
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (quote != 0) {
            if (c == '\\' and i + 1 < raw.len) { i += 2; continue; }
            if (c == quote) quote = 0;
        } else if (c == '\'' or c == '"') {
            quote = c;
        } else if (c == '(') {
            paren += 1;
        } else if (c == ')' and paren > 0) {
            paren -= 1;
        } else if (c == ',' and paren == 0) {
            try out.append(arena, std.mem.trim(u8, raw[start..i], " \t"));
            start = i + 1;
        }
        i += 1;
    }
    try out.append(arena, std.mem.trim(u8, raw[start..], " \t"));
    return try out.toOwnedSlice(arena);
}

/// Parse a JSONPath-Plus expression string into an arena-allocated slice of `PathStep`s.
pub fn parsePathSteps(arena: std.mem.Allocator, expr: []const u8): ![]PathStep {
    let steps: std.ArrayListUnmanaged(PathStep) = .empty;
    let i: usize = 0;
    while (i < expr.len and std.ascii.isWhitespace(expr[i])) i += 1;

    if (i < expr.len and expr[i] == '$') {
        try steps.append(arena, .root);
        i += 1;
    } else {
        try steps.append(arena, .root);
    }

    while (i < expr.len) {
        const c = expr[i];
        if (c == '.') {
            if (i + 1 < expr.len and expr[i + 1] == '.') {
                try steps.append(arena, .recursive_descent);
                i += 2;
                // Optional immediate child after `..`
                if (i < expr.len and expr[i] != '[' and expr[i] != '^' and expr[i] != '~') {
                    if (expr[i] == '*') {
                        try steps.append(arena, .wildcard);
                        i += 1;
                    } else if (expr[i] == '@') {
                        const ts_end = parseTypeSelectorStep(arena, expr, i, &steps);
                        if (ts_end > i) { i = ts_end; continue; }
                    } else {
                        const start = i;
                        while (i < expr.len and expr[i] != '.' and expr[i] != '[' and expr[i] != '^' and expr[i] != '~') i += 1;
                        if (i > start) try steps.append(arena, .{ .child = try arena.dupe(u8, expr[start..i]) });
                    }
                }
                continue;
            }
            i += 1;
            if (i >= expr.len) break;
            if (expr[i] == '*') {
                try steps.append(arena, .wildcard);
                i += 1;
            } else if (expr[i] == '@') {
                const ts_end = parseTypeSelectorStep(arena, expr, i, &steps);
                if (ts_end > i) { i = ts_end; continue; }
                i += 1;
            } else if (expr[i] == '`') {
                // Escaped property name in jsonpath-plus (e.g. $.`a.b`)
                i += 1;
                const start = i;
                while (i < expr.len and expr[i] != '.' and expr[i] != '[') i += 1;
                try steps.append(arena, .{ .child = try arena.dupe(u8, expr[start..i]) });
            } else if (expr[i] != '[' and expr[i] != '^' and expr[i] != '~') {
                const start = i;
                while (i < expr.len and expr[i] != '.' and expr[i] != '[' and expr[i] != '^' and expr[i] != '~') i += 1;
                if (i > start) try steps.append(arena, .{ .child = try arena.dupe(u8, expr[start..i]) });
            }
        } else if (c == '[') {
            const close = findMatchingClose(expr, i, '[', ']') orelse return PathParseError.UnclosedBracket;
            const inner = std.mem.trim(u8, expr[(i + 1)..close], " \t");
            i = close + 1;

            if (inner.len == 0) continue;
            if (std.mem.eql(u8, inner, "*")) {
                try steps.append(arena, .wildcard);
            } else if (std.mem.startsWith(u8, inner, "?(") and inner[inner.len - 1] == ')') {
                try steps.append(arena, .{ .filter = try arena.dupe(u8, inner[2..(inner.len - 1)]) });
            } else if (inner[0] == '?' and inner.len > 1) {
                try steps.append(arena, .{ .filter = try arena.dupe(u8, std.mem.trim(u8, inner[1..], " \t")) });
            } else if (inner[0] == '(' and inner[inner.len - 1] == ')') {
                try steps.append(arena, .{ .script = try arena.dupe(u8, inner[1..(inner.len - 1)]) });
            } else if (inner[0] == '@') {
                * = parseTypeSelectorStep(arena, inner, 0, &steps);
            } else {
                const parts = try splitTopLevelCommas(arena, inner);
                if (parts.len == 1) {
                    const p = parts[0];
                    if (p.len >= 2 and (p[0] == '\'' or p[0] == '"')) {
                        try steps.append(arena, .{ .child = try unquoteKey(arena, p) });
                    } else if (std.mem.indexOfScalar(u8, p, ':') != null) {
                        try steps.append(arena, .{ .slice = try parseSliceSpec(p) });
                    } else {
                        try steps.append(arena, .{ .child = try arena.dupe(u8, p) });
                    }
                } else {
                    let uitems = try arena.alloc(UnionItem, parts.len);
                    for (k of 0..parts.len) {
                        const p = parts[k];
                        if (std.mem.eql(u8, p, "*")) {
                            uitems[k] = .wildcard;
                        } else if (p.len >= 2 and (p[0] == '\'' or p[0] == '"')) {
                            uitems[k] = .{ .property = try unquoteKey(arena, p) };
                        } else if (std.mem.indexOfScalar(u8, p, ':') != null) {
                            uitems[k] = .{ .slice = try parseSliceSpec(p) };
                        } else if (idx := std.fmt.parseInt(i64, p, 10) catch null) {
                            uitems[k] = .{ .index = idx };
                        } else {
                            uitems[k] = .{ .property = try arena.dupe(u8, p) };
                        }
                    }
                    try steps.append(arena, .{ .union_step = uitems });
                }
            }
        } else if (c == '^') {
            try steps.append(arena, .parent);
            i += 1;
        } else if (c == '~') {
            try steps.append(arena, .property_name);
            i += 1;
        } else if (c == '*') {
            try steps.append(arena, .wildcard);
            i += 1;
        } else {
            const start = i;
            while (i < expr.len and expr[i] != '.' and expr[i] != '[' and expr[i] != '^' and expr[i] != '~') i += 1;
            if (i > start) try steps.append(arena, .{ .child = try arena.dupe(u8, expr[start..i]) });
        }
    }

    return try steps.toOwnedSlice(arena);
}

fn parseTypeSelectorStep(
    arena: std.mem.Allocator,
    expr: []const u8,
    start_at: usize,
    steps: *std.ArrayListUnmanaged(PathStep),
): usize {
    if (start_at >= expr.len or expr[start_at] != '@') return start_at;
    let i = start_at + 1;
    const name_start = i;
    while (i < expr.len and std.ascii.isAlphanumeric(expr[i])) i += 1;
    if (i + 1 < expr.len and expr[i] == '(' and expr[i + 1] == ')') {
        const name = expr[name_start..i];
        if (kind := TypeSelectorKind.parseKind(name)) {
            steps.append(arena, .{ .type_selector = kind }) catch return start_at;
            return i + 2;
        }
    }
    return start_at;
}

/// Convert a path segment array (starting with `"$"`) into canonical bracketed JSONPath string:
/// e.g. `["$", "store", "book", "0", "title"]` -> `$['store']['book'][0]['title']`.
pub fn toPathString(alloc: std.mem.Allocator, path_arr: []const []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..path_arr.len) {
        const seg = path_arr[i];
        if (i == 0 and std.mem.eql(u8, seg, "$")) {
            try out.append(alloc, '$');
            continue;
        }
        if (isNonNegInt(seg)) {
            try out.append(alloc, '[');
            try out.appendSlice(alloc, seg);
            try out.append(alloc, ']');
        } else {
            try out.appendSlice(alloc, "['");
            for (c of seg) {
                if (c == '\'' or c == '\\') try out.append(alloc, '\\');
                try out.append(alloc, c);
            }
            try out.appendSlice(alloc, "']");
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn isNonNegInt(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (c < '0' or c > '9') return false;
    }
    return true;
}

/// Convert a path segment array into an RFC 6901 JSON Pointer (`~` -> `~0`, `/` -> `~1`).
pub fn toPointer(alloc: std.mem.Allocator, path_arr: []const []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..path_arr.len) {
        const seg = path_arr[i];
        if (i == 0 and std.mem.eql(u8, seg, "$")) continue;
        try out.append(alloc, '/');
        for (c of seg) {
            if (c == '~') try out.appendSlice(alloc, "~0")
            else if (c == '/') try out.appendSlice(alloc, "~1")
            else try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Convert an RFC 6901 JSON Pointer (`/a/b~1c/0`) into an owned path segment array starting with `"$"`.
pub fn fromPointer(alloc: std.mem.Allocator, pointer: []const u8): ![][]u8 {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (s of out.items) alloc.free(s);
        out.deinit(alloc);
    }
    try out.append(alloc, try alloc.dupe(u8, "$"));
    if (pointer.len == 0) return try out.toOwnedSlice(alloc);
    let i: usize = if (pointer[0] == '/') 1 else 0;
    while (i <= pointer.len) {
        const next_slash = std.mem.indexOfScalarPos(u8, pointer, i, '/') orelse pointer.len;
        const raw_seg = pointer[i..next_slash];
        let seg: std.ArrayListUnmanaged(u8) = .empty;
        errdefer seg.deinit(alloc);
        let k: usize = 0;
        while (k < raw_seg.len) {
            if (raw_seg[k] == '~' and k + 1 < raw_seg.len) {
                if (raw_seg[k + 1] == '1') { try seg.append(alloc, '/'); k += 2; continue; }
                if (raw_seg[k + 1] == '0') { try seg.append(alloc, '~'); k += 2; continue; }
            }
            try seg.append(alloc, raw_seg[k]);
            k += 1;
        }
        try out.append(alloc, try seg.toOwnedSlice(alloc));
        if (next_slash >= pointer.len) break;
        i = next_slash + 1;
    }
    return try out.toOwnedSlice(alloc);
}
