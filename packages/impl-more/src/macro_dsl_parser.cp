// impl_more::macro_dsl_parser — Multi-line declarative macro DSL parser for display_enum, from_str & fmt lists
const std = @import("std");
import { DisplayVariant, DisplayVariantKind } from "./display.cp";
import { FmtTrait } from "./fmt.cp";
import { FromStrArm } from "./from_str.cp";
import { ImplMoreError } from "./generics.cp";

/// Parsed single `lhs => rhs` arm inside a multi-line declarative macro block.
pub struct DslArm {
    pub lhs: []u8,
    pub rhs: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.lhs); }
        unsafe { allocator.free(_.rhs); }
    }
}

/// Split a comma/semicolon-separated list respecting quotes and nested `()`, `[]`, `{}`.
pub fn splitTopLevelItems(allocator: std.mem.Allocator, src: []const u8, delim: u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);

    let depth: usize = 0;
    let in_str = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c == '"' and (i == 0 or src[i - 1] != '\\')) {
            in_str = !in_str;
            continue;
        }
        if (in_str) continue;
        if (c == '(' or c == '[' or c == '{') {
            depth += 1;
        } else if (c == ')' or c == ']' or c == '}') {
            if (depth > 0) depth -= 1;
        } else if (c == delim and depth == 0) {
            const seg = std.mem.trim(u8, src[start..i], " \t\r\n");
            if (seg.len > 0) try out.append(allocator, seg);
            start = i + 1;
        }
    }
    const tail = std.mem.trim(u8, src[start..], " \t\r\n");
    if (tail.len > 0) try out.append(allocator, tail);
    return try out.toOwnedSlice(allocator);
}

/// Parse a list of `lhs => rhs` arms separated by `;` or `,`.
pub fn parseDslArms(allocator: std.mem.Allocator, body: []const u8, sep: u8): ![]DslArm {
    const raw_items = try splitTopLevelItems(allocator, body, sep);
    defer { unsafe { allocator.free(raw_items); } }

    let arms: std.ArrayList(DslArm) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < arms.items.len) : (i += 1) arms.items[i].deinit(allocator);
        arms.deinit(allocator);
    }

    for (item of raw_items) {
        const arrow = std.mem.indexOf(u8, item, "=>") orelse return ImplMoreError.InvalidMacroSyntax;
        const lhs = std.mem.trim(u8, item[0..arrow], " \t\r\n");
        const rhs = std.mem.trim(u8, item[arrow + 2 ..], " \t\r\n");
        if (lhs.len == 0 or rhs.len == 0) return ImplMoreError.InvalidMacroSyntax;
        const dl = try unsafe { allocator.dupe(u8, lhs) };
        errdefer { unsafe { allocator.free(dl); } }
        const dr = try unsafe { allocator.dupe(u8, rhs) };
        try arms.append(allocator, .{ .lhs = dl, .rhs = dr });
    }
    return try arms.toOwnedSlice(allocator);
}

/// Parse a comma-separated list of `core::fmt` trait names (`"Display, Debug, LowerHex"`).
pub fn parseFmtTraitList(allocator: std.mem.Allocator, list_str: []const u8): ![]FmtTrait {
    const tokens = try splitTopLevelItems(allocator, list_str, ',');
    defer { unsafe { allocator.free(tokens); } }
    if (tokens.len == 0) return ImplMoreError.EmptyVariantList;

    let out: std.ArrayList(FmtTrait) = .empty;
    errdefer out.deinit(allocator);
    for (tok of tokens) {
        const ft = FmtTrait.parse(tok) orelse return ImplMoreError.InvalidMacroSyntax;
        try out.append(allocator, ft);
    }
    return try out.toOwnedSlice(allocator);
}

/// Strip surrounding double quotes from a string literal slice if present.
pub fn unquoteLiteral(raw: []const u8): []const u8 {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (t.len >= 2 and t[0] == '"' and t[t.len - 1] == '"') {
        return t[1 .. t.len - 1];
    }
    return t;
}

/// Owned variant of `FromStrArm` parsed from DSL text.
pub struct OwnedFromStrArm {
    pub literal: []u8,
    pub variant_name: []u8,

    pub fn asBorrowed(): FromStrArm {
        return .{ .literal = _.literal, .variant_name = _.variant_name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.literal); }
        unsafe { allocator.free(_.variant_name); }
    }
}

/// Parse `"get" => Get; "post" => Post` into owned `FromStrArm` descriptors.
pub fn parseFromStrDsl(allocator: std.mem.Allocator, body: []const u8): ![]OwnedFromStrArm {
    const arms = try parseDslArms(allocator, body, ';');
    defer {
        let i: usize = 0;
        while (i < arms.len) : (i += 1) arms[i].deinit(allocator);
        unsafe { allocator.free(arms); }
    }

    let out: std.ArrayList(OwnedFromStrArm) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }

    for (arm of arms) {
        const lit = unquoteLiteral(arm.lhs);
        if (lit.len == 0) return ImplMoreError.MissingFormatString;
        const dl = try unsafe { allocator.dupe(u8, lit) };
        errdefer { unsafe { allocator.free(dl); } }
        const dv = try unsafe { allocator.dupe(u8, arm.rhs) };
        try out.append(allocator, .{ .literal = dl, .variant_name = dv });
    }
    return try out.toOwnedSlice(allocator);
}

/// Owned descriptor for a parsed `impl_display_enum!` variant arm.
pub struct OwnedDisplayArm {
    pub name: []u8,
    pub kind: DisplayVariantKind,
    pub fmt_str: []u8,

    pub fn asBorrowed(): DisplayVariant {
        return .{
            .name = _.name,
            .kind = _.kind,
            .bindings = &.{},
            .fmt_str = _.fmt_str,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.fmt_str); }
    }
}

/// Parse `NotFound => "not found"; Io(_) => transparent` into `OwnedDisplayArm` descriptors.
pub fn parseDisplayEnumDsl(allocator: std.mem.Allocator, body: []const u8): ![]OwnedDisplayArm {
    const arms = try parseDslArms(allocator, body, ';');
    defer {
        let i: usize = 0;
        while (i < arms.len) : (i += 1) arms[i].deinit(allocator);
        unsafe { allocator.free(arms); }
    }

    let out: std.ArrayList(OwnedDisplayArm) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }

    for (arm of arms) {
        let kind: DisplayVariantKind = .Unit;
        let name_slice: []const u8 = arm.lhs;
        if (lp := std.mem.indexOfScalar(u8, arm.lhs, '(')) {
            name_slice = std.mem.trim(u8, arm.lhs[0..lp], " \t");
            kind = if (std.mem.eql(u8, arm.rhs, "transparent")) .Transparent else .Tuple;
        } else if (lb := std.mem.indexOfScalar(u8, arm.lhs, '{')) {
            name_slice = std.mem.trim(u8, arm.lhs[0..lb], " \t");
            kind = .Struct;
        }
        const fmt = unquoteLiteral(arm.rhs);
        const dn = try unsafe { allocator.dupe(u8, name_slice) };
        errdefer { unsafe { allocator.free(dn); } }
        const df = try unsafe { allocator.dupe(u8, fmt) };
        try out.append(allocator, .{ .name = dn, .kind = kind, .fmt_str = df });
    }
    return try out.toOwnedSlice(allocator);
}
