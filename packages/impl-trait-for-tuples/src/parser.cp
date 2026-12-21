// High-level mode detection & Rust trait/impl header parsing helpers mirroring `FullOrSemiAutomatic`.

const std = @import("std");
import { ImplTuplesError, MinMax, isIdentChar } from "./utils.cp";
import { TraitDef, fullAutomaticImpl } from "./full_automatic.cp";
import { SemiImplDef, semiAutomaticImpl } from "./semi_automatic.cp";

/// Mode detected from the leading tokens of an annotated item (`trait` vs `impl`).
pub enum ImplMode {
    FullAutomatic,
    SemiAutomatic,
}

/// Skip leading outer attributes `#[...]` and optional `unsafe` keyword to classify
/// whether an item is a `trait` (full-automatic) or `impl` (semi-automatic),
/// mirroring upstream `FullOrSemiAutomatic::parse`.
pub fn detectImplMode(src: []const u8): !ImplMode {
    let i: usize = 0;
    while (i < src.len) {
        // Skip whitespace
        while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\r' or src[i] == '\n')) : (i += 1) {}
        if (i >= src.len) break;

        // Skip line comments `//...`
        if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '/') {
            while (i < src.len and src[i] != '\n') : (i += 1) {}
            continue;
        }

        // Skip outer attribute `#[...]`
        if (i + 1 < src.len and src[i] == '#' and src[i + 1] == '[') {
            let depth: usize = 0;
            i += 1;
            while (i < src.len) {
                if (src[i] == '[') {
                    depth += 1;
                } else if (src[i] == ']') {
                    if (depth > 0) depth -= 1;
                    if (depth == 0) {
                        i += 1;
                        break;
                    }
                }
                i += 1;
            }
            continue;
        }

        // Read keyword
        const start = i;
        while (i < src.len and isIdentChar(src[i])) : (i += 1) {}
        const kw = src[start..i];
        if (std.mem.eql(u8, kw, "unsafe")) continue;
        if (std.mem.eql(u8, kw, "impl")) return .SemiAutomatic;
        if (std.mem.eql(u8, kw, "trait") or std.mem.eql(u8, kw, "pub")) return .FullAutomatic;
        return ImplTuplesError.InvalidForTuplesSyntax;
    }
    return ImplTuplesError.InvalidForTuplesSyntax;
}

/// Parsed summary of a `#[impl_for_tuples(...)]` attribute invocation.
pub struct ParsedMacroHeader {
    pub min_max: MinMax,
    pub mode: ImplMode,
    pub is_unsafe: bool,
    pub outer_attr_count: usize,
}

/// Inspect raw macro arguments and item source to return a `ParsedMacroHeader`.
pub fn parseMacroHeader(raw_args: []const u8, item_src: []const u8): !ParsedMacroHeader {
    const mm = try MinMax.parse(raw_args);
    const mode = try detectImplMode(item_src);

    let outer_attrs: usize = 0;
    let is_unsafe = false;
    let i: usize = 0;
    while (i < item_src.len) {
        while (i < item_src.len and (item_src[i] == ' ' or item_src[i] == '\t' or item_src[i] == '\r' or item_src[i] == '\n')) : (i += 1) {}
        if (i >= item_src.len) break;
        if (i + 1 < item_src.len and item_src[i] == '#' and item_src[i + 1] == '[') {
            outer_attrs += 1;
            let depth: usize = 0;
            i += 1;
            while (i < item_src.len) {
                if (item_src[i] == '[') depth += 1;
                if (item_src[i] == ']') {
                    if (depth > 0) depth -= 1;
                    if (depth == 0) {
                        i += 1;
                        break;
                    }
                }
                i += 1;
            }
            continue;
        }
        const start = i;
        while (i < item_src.len and isIdentChar(item_src[i])) : (i += 1) {}
        const kw = item_src[start..i];
        if (std.mem.eql(u8, kw, "unsafe")) {
            is_unsafe = true;
            continue;
        }
        break;
    }

    return .{
        .min_max = mm,
        .mode = mode,
        .is_unsafe = is_unsafe,
        .outer_attr_count = outer_attrs,
    };
}

/// Count the total number of tuple `impl` blocks generated for a given `MinMax`.
pub fn generatedImplCount(mm: MinMax): usize {
    const start = mm.startLen();
    if (mm.max < start) return 0;
    return (mm.max - start) + 1;
}

/// Render a full-automatic output including the original trait declaration stub followed by all tuple impls.
pub fn renderFullWithTraitHeader(
    allocator: std.mem.Allocator,
    args: []const u8,
    def: TraitDef,
): ![]u8 {
    const mm = try MinMax.parse(args);
    const impls = try fullAutomaticImpl(allocator, def, mm.min, mm.max);
    defer { unsafe { allocator.free(impls); } }

    const vis = if (def.visibility.len > 0)
        try std.fmt.allocPrint(allocator, "{s} ", .{def.visibility})
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(vis); } }

    const unsafe_kw = if (def.is_unsafe) "unsafe " else "";
    return std.fmt.allocPrint(
        allocator,
        "{s}{s}trait {s}{s}{s} {{ /* ... */ }}\n\n{s}",
        .{ vis, unsafe_kw, def.ident, def.generics, def.where_clause, impls },
    );
}

/// Dispatch helper: run either full-automatic or semi-automatic expansion based on `mode`.
pub fn expandByMode(
    allocator: std.mem.Allocator,
    mode: ImplMode,
    args: []const u8,
    trait_def: TraitDef?,
    semi_def: SemiImplDef?,
): ![]u8 {
    const mm = try MinMax.parse(args);
    return switch (mode) {
        .FullAutomatic => {
            const td = trait_def orelse return ImplTuplesError.InvalidForTuplesSyntax;
            return fullAutomaticImpl(allocator, td, mm.min, mm.max);
        },
        .SemiAutomatic => {
            const sd = semi_def orelse return ImplTuplesError.MissingTraitInSemiAuto;
            return semiAutomaticImpl(allocator, sd, mm.min, mm.max);
        },
    };
}
