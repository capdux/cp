// Shared tuple-element generic helpers & identifier substitution utilities for `impl-trait-for-tuples`.

const std = @import("std");

pub const ImplTuplesError = error{
    MissingMacroArgs,
    TooManyMacroArgs,
    InvalidMinMaxOrder,
    InvalidIntegerArg,
    FullAutoUnsupportedItem,
    FullAutoUnsupportedReturnType,
    MissingTraitInSemiAuto,
    InvalidTuplePlaceholder,
    CustomWhereNotAllowedHere,
    DuplicateCustomWhereClause,
    NonStaticCallInStaticMethod,
    InvalidForTuplesSyntax,
    InvalidCustomTraitBound,
    UnexpectedSeparator,
    OutOfMemory,
};

/// Parsed `#[impl_for_tuples(max)]` or `#[impl_for_tuples(min, max)]` bounds.
pub struct MinMax {
    pub min: usize?,
    pub max: usize,

    pub static fn parse(raw_args: []const u8): !MinMax {
        const trimmed = std.mem.trim(u8, raw_args, " \t\r\n");
        if (trimmed.len == 0) return ImplTuplesError.MissingMacroArgs;

        let parts: [3][]const u8 = .{ "", "", "" };
        let count: usize = 0;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= trimmed.len) {
            if (i == trimmed.len or trimmed[i] == ',') {
                const seg = std.mem.trim(u8, trimmed[start..i], " \t\r\n");
                if (seg.len > 0) {
                    if (count >= 2) return ImplTuplesError.TooManyMacroArgs;
                    parts[count] = seg;
                    count += 1;
                }
                start = i + 1;
            }
            i += 1;
        }

        if (count == 0) return ImplTuplesError.MissingMacroArgs;
        if (count == 1) {
            const max_val = std.fmt.parseInt(usize, parts[0], 10) catch return ImplTuplesError.InvalidIntegerArg;
            return .{ .min = null, .max = max_val };
        }
        const min_val = std.fmt.parseInt(usize, parts[0], 10) catch return ImplTuplesError.InvalidIntegerArg;
        const max_val = std.fmt.parseInt(usize, parts[1], 10) catch return ImplTuplesError.InvalidIntegerArg;
        if (min_val >= max_val) return ImplTuplesError.InvalidMinMaxOrder;
        return .{ .min = min_val, .max = max_val };
    }

    pub fn startLen(): usize {
        return _.min orelse 0;
    }
}

/// Generate `TupleElement0`, `TupleElement1`, ... identifiers up to `count`.
pub fn generateTupleElementIdents(allocator: std.mem.Allocator, count: usize): ![][]u8 {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            allocator.free(out.items[k]);
            k += 1;
        }
        out.deinit(allocator);
    }
    let i: usize = 0;
    while (i < count) {
        const id = try std.fmt.allocPrint(allocator, "TupleElement{d}", .{i});
        try out.append(allocator, id);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub fn freeOwnedStrings(allocator: std.mem.Allocator, items: [][]u8) {
    let i: usize = 0;
    while (i < items.len) {
        allocator.free(items[i]);
        i += 1;
    }
    allocator.free(items);
}

pub fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
}

pub fn isReferenceType(ty: []const u8): bool {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    return t.len > 0 and t[0] == '&';
}

pub fn isUnitReturnType(ret_ty: []const u8): bool {
    const t = std.mem.trim(u8, ret_ty, " \t\r\n");
    if (t.len == 0) return true;
    return std.mem.eql(u8, t, "()");
}

/// Format the tuple type `(TupleElement0, TupleElement1, )` or `(&TupleElement0, ...)`
/// matching upstream `( #( #tuple_elements, )* )`.
pub fn formatTupleSelfType(allocator: std.mem.Allocator, tuples: []const []const u8, ref_tuples: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '(');
    let i: usize = 0;
    while (i < tuples.len) {
        if (i > 0) try out.append(allocator, ' ');
        if (ref_tuples) try out.append(allocator, '&');
        try out.appendSlice(allocator, tuples[i]);
        try out.append(allocator, ',');
        i += 1;
    }
    try out.append(allocator, ')');
    return out.toOwnedSlice(allocator);
}

/// Merge existing generic parameters with tuple element generics (`TupleElement0: Bound, ...`).
pub fn buildImplGenerics(
    allocator: std.mem.Allocator,
    existing_generics: []const u8,
    tuples: []const []const u8,
    bound: ([]const u8)?,
): ![]u8 {
    let inner_existing = std.mem.trim(u8, existing_generics, " \t\r\n");
    if (inner_existing.len >= 2 and inner_existing[0] == '<' and inner_existing[inner_existing.len - 1] == '>') {
        inner_existing = std.mem.trim(u8, inner_existing[1 .. inner_existing.len - 1], " \t\r\n");
    }
    if (inner_existing.len == 0 and tuples.len == 0) {
        return allocator.dupe(u8, "");
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '<');
    let need_comma = false;
    if (inner_existing.len > 0) {
        try out.appendSlice(allocator, inner_existing);
        need_comma = true;
    }
    let i: usize = 0;
    while (i < tuples.len) {
        if (need_comma) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, tuples[i]);
        if (b := bound) {
            if (b.len > 0) {
                try out.appendSlice(allocator, ": ");
                try out.appendSlice(allocator, b);
            }
        }
        need_comma = true;
        i += 1;
    }
    try out.append(allocator, '>');
    return out.toOwnedSlice(allocator);
}

/// Replace all whole-word occurrences of `search` in `src` with `replace`.
pub fn replaceWholeIdent(allocator: std.mem.Allocator, src: []const u8, search: []const u8, replace: []const u8): ![]u8 {
    if (search.len == 0) return allocator.dupe(u8, src);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < src.len) {
        if (i + search.len <= src.len and std.mem.eql(u8, src[i .. i + search.len], search)) {
            const left_ok = i == 0 or !isIdentChar(src[i - 1]);
            const right_ok = (i + search.len == src.len) or !isIdentChar(src[i + search.len]);
            if (left_ok and right_ok) {
                try out.appendSlice(allocator, replace);
                i += search.len;
                continue;
            }
        }
        try out.append(allocator, src[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
