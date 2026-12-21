// Source: crates.io/sealed@0.7.0 (https://github.com/jmg-duarte/sealed-rs, MIT OR Apache-2.0) | Upstream LOC: 314 -> CP LOC: 258 (82.2%)
// Sealed trait pattern attribute expander: generates private `__seal_<trait>` modules, supertrait bounds, and `impl Sealed` blocks.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const SealedError = error{
    PubVisibilityDisallowed,
    DuplicateEraseArgument,
    DuplicateVisibilityArgument,
    UnknownArgument,
    ExpectedTraitOrImpl,
    MissingTraitInImpl,
    OutOfMemory,
};

/// Visibility of the generated `__seal_<trait>` module (bare `pub` is explicitly forbidden).
pub enum SealVisibility {
    Private,
    PubCrate,
    PubSuper,
    PubInPath,

    pub fn format(allocator: std.mem.Allocator, in_path: []const u8): ![]u8 {
        return switch (_) {
            .Private => unsafe { allocator.dupe(u8, "") },
            .PubCrate => unsafe { allocator.dupe(u8, "pub(crate) ") },
            .PubSuper => unsafe { allocator.dupe(u8, "pub(super) ") },
            .PubInPath => std.fmt.allocPrint(allocator, "pub(in {s}) ", .{in_path}),
        };
    }
}

/// Parsed arguments of `#[sealed(...)]` (`erase`, `pub(crate)`, `pub(super)`, `pub(in some::path)`).
pub struct TraitArguments {
    pub visibility: SealVisibility,
    pub in_path: []const u8,
    pub erased: bool,

    pub static fn default(): TraitArguments {
        return TraitArguments{
            .visibility = SealVisibility.Private,
            .in_path = "",
            .erased = false,
        };
    }

    /// Parse comma-separated arguments inside `#[sealed(...)]`.
    pub static fn parse(raw_args: []const u8): !TraitArguments {
        let res = TraitArguments.default();
        let has_vis = false;
        const s = std.mem.trim(u8, raw_args, " \t\n\r");
        if (s.len == 0) return res;

        let pos: usize = 0;
        while (pos < s.len) {
            const comma = findTopLevelComma(s, pos) orelse s.len;
            const part = std.mem.trim(u8, s[pos..comma], " \t\n\r");
            if (part.len > 0) {
                if (std.mem.eql(u8, part, "erase")) {
                    if (res.erased) return SealedError.DuplicateEraseArgument;
                    res.erased = true;
                } else if (std.mem.eql(u8, part, "pub")) {
                    return SealedError.PubVisibilityDisallowed;
                } else if (std.mem.eql(u8, part, "pub(crate)")) {
                    if (has_vis) return SealedError.DuplicateVisibilityArgument;
                    res.visibility = SealVisibility.PubCrate;
                    has_vis = true;
                } else if (std.mem.eql(u8, part, "pub(super)")) {
                    if (has_vis) return SealedError.DuplicateVisibilityArgument;
                    res.visibility = SealVisibility.PubSuper;
                    has_vis = true;
                } else if (std.mem.startsWith(u8, part, "pub(in ") and part[part.len - 1] == ')') {
                    if (has_vis) return SealedError.DuplicateVisibilityArgument;
                    res.visibility = SealVisibility.PubInPath;
                    res.in_path = std.mem.trim(u8, part[7 .. part.len - 1], " \t");
                    has_vis = true;
                } else {
                    return SealedError.UnknownArgument;
                }
            }
            pos = if (comma < s.len) comma + 1 else s.len;
        }
        return res;
    }
}

/// Compute the sealing module name `__seal_<snake_case_trait>` (mirrors `seal_name`).
pub fn sealModuleName(allocator: std.mem.Allocator, trait_ident: []const u8): ![]u8 {
    const clean = if (std.mem.startsWith(u8, trait_ident, "r#")) trait_ident[2..] else trait_ident;
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("__seal_");
    let i: usize = 0;
    while (i < clean.len) {
        const ch = clean[i];
        if (ch >= 'A' and ch <= 'Z') {
            if (i > 0 and clean[i - 1] >= 'a' and clean[i - 1] <= 'z') {
                try out.appendByte('_');
            }
            try out.appendByte(ch + 32);
        } else {
            try out.appendByte(ch);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Trait declaration descriptor passed to `expandSealedTrait`.
pub struct TraitDecl {
    pub visibility: []const u8,
    pub ident: []const u8,
    pub generics: []const u8,
    pub supertraits: []const u8,
    pub where_clause: []const u8,
    pub body: []const u8,

    pub static fn init(visibility: []const u8, ident: []const u8, body: []const u8): TraitDecl {
        return TraitDecl{
            .visibility = visibility,
            .ident = ident,
            .generics = "",
            .supertraits = "",
            .where_clause = "",
            .body = body,
        };
    }

    pub fn withGenerics(generics: []const u8, supertraits: []const u8, where_clause: []const u8): TraitDecl {
        return TraitDecl{
            .visibility = _.visibility,
            .ident = _.ident,
            .generics = generics,
            .supertraits = supertraits,
            .where_clause = where_clause,
            .body = _.body,
        };
    }
}

/// Impl block descriptor passed to `expandSealedImpl`.
pub struct ImplDecl {
    pub generics: []const u8,
    pub trait_path: []const u8,
    pub self_ty: []const u8,
    pub where_clause: []const u8,
    pub body: []const u8,

    pub static fn init(trait_path: []const u8, self_ty: []const u8, body: []const u8): ImplDecl {
        return ImplDecl{
            .generics = "",
            .trait_path = trait_path,
            .self_ty = self_ty,
            .where_clause = "",
            .body = body,
        };
    }

    pub fn withGenerics(generics: []const u8, where_clause: []const u8): ImplDecl {
        return ImplDecl{
            .generics = generics,
            .trait_path = _.trait_path,
            .self_ty = _.self_ty,
            .where_clause = where_clause,
            .body = _.body,
        };
    }
}

/// Expand `#[sealed(...)]` on a trait declaration (mirrors `parse_sealed_trait`).
pub fn expandSealedTrait(
    allocator: std.mem.Allocator,
    decl: TraitDecl,
    args: TraitArguments,
): ![]u8 {
    const seal_mod = try sealModuleName(allocator, decl.ident);
    defer { unsafe { allocator.free(seal_mod); } }
    const vis_str = try args.visibility.format(allocator, args.in_path);
    defer { unsafe { allocator.free(vis_str); } }

    const trait_vis = if (decl.visibility.len > 0) try std.fmt.allocPrint(allocator, "{s} ", .{decl.visibility}) else try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(trait_vis); } }

    const super_bound = if (decl.supertraits.len > 0)
        try std.fmt.allocPrint(allocator, "{s} + {s}::Sealed{s}", .{ decl.supertraits, seal_mod, decl.generics })
    else
        try std.fmt.allocPrint(allocator, "{s}::Sealed{s}", .{ seal_mod, decl.generics });
    defer { unsafe { allocator.free(super_bound); } }

    const mod_body = if (args.erased)
        try std.fmt.allocPrint(allocator, "    pub trait Sealed{s} {{}}", .{decl.generics})
    else if (decl.supertraits.len > 0)
        try std.fmt.allocPrint(allocator, "    use super::*;\n    pub trait Sealed{s}: {s} {s} {{}}", .{ decl.generics, decl.supertraits, decl.where_clause })
    else
        try std.fmt.allocPrint(allocator, "    use super::*;\n    pub trait Sealed{s} {s} {{}}", .{ decl.generics, decl.where_clause });
    defer { unsafe { allocator.free(mod_body); } }

    return std.fmt.allocPrint(
        allocator,
        "{s}trait {s}{s}: {s} {s} {s}\n#[doc(hidden)]\n{s}mod {s} {{\n{s}\n}}",
        .{ trait_vis, decl.ident, decl.generics, super_bound, decl.where_clause, decl.body, vis_str, seal_mod, mod_body },
    );
}

/// Expand `#[sealed]` on `impl Trait for Type` (mirrors `parse_sealed_impl`).
pub fn expandSealedImpl(allocator: std.mem.Allocator, decl: ImplDecl): ![]u8 {
    if (decl.trait_path.len == 0) return SealedError.MissingTraitInImpl;

    // Split `a::b::Trait` into module prefix `a::b::` and trait ident `Trait`.
    const last_sep = lastDoubleColon(decl.trait_path);
    const mod_prefix = if (idx := last_sep) decl.trait_path[0 .. idx + 2] else "";
    const trait_ident = if (idx := last_sep) decl.trait_path[idx + 2 ..] else decl.trait_path;

    const seal_mod = try sealModuleName(allocator, trait_ident);
    defer { unsafe { allocator.free(seal_mod); } }

    return std.fmt.allocPrint(
        allocator,
        "impl{s} {s} for {s} {s} {s}\nimpl{s} {s}{s}::Sealed for {s} {s} {{}}",
        .{
            decl.generics,
            decl.trait_path,
            decl.self_ty,
            decl.where_clause,
            decl.body,
            decl.generics,
            mod_prefix,
            seal_mod,
            decl.self_ty,
            decl.where_clause,
        },
    );
}

fn lastDoubleColon(s: []const u8): usize? {
    let i = s.len;
    while (i >= 2) {
        if (s[i - 2] == ':' and s[i - 1] == ':') return i - 2;
        i -= 1;
    }
    return null;
}

fn findTopLevelComma(s: []const u8, start: usize): usize? {
    let depth: usize = 0;
    let i = start;
    while (i < s.len) {
        if (s[i] == '(') {
            depth += 1;
        } else if (s[i] == ')') {
            if (depth > 0) depth -= 1;
        } else if (s[i] == ',' and depth == 0) {
            return i;
        }
        i += 1;
    }
    return null;
}
