// impl_more::macro_catalog — Complete reference catalog of all 22 impl-more declarative macros
const std = @import("std");
import { MacroKind } from "./macro_engine.cp";

/// Logical category grouping `impl-more` macros.
pub const MacroCategory = enum {
    Conversion,
    Deref,
    Formatting,
    Error,
    Parsing,
    Iteration,

    pub fn label(): []const u8 {
        return switch (_) {
            .Conversion => "conversion",
            .Deref => "deref",
            .Formatting => "formatting",
            .Error => "error",
            .Parsing => "parsing",
            .Iteration => "iteration",
        };
    }
};

/// Documentation metadata for a single `impl-more` macro.
pub struct MacroDocEntry {
    pub kind: MacroKind,
    pub category: MacroCategory,
    pub target_trait: []const u8,
    pub summary: []const u8,
    pub example: []const u8,
}

/// Complete 22-entry catalog of all macros exported by `impl-more`.
pub const MACRO_CATALOG: [22]MacroDocEntry = .{
    .{ .kind = .ImplAsRef, .category = .Conversion, .target_trait = "AsRef", .summary = "Implement AsRef<T> directly on a newtype field", .example = "impl_as_ref!(MyType => str);" },
    .{ .kind = .ImplAsMut, .category = .Conversion, .target_trait = "AsMut", .summary = "Implement AsMut<T> directly on a newtype field", .example = "impl_as_mut!(MyType => [u8]);" },
    .{ .kind = .ForwardAsRef, .category = .Conversion, .target_trait = "AsRef", .summary = "Forward AsRef<T> through an inner field's AsRef", .example = "forward_as_ref!(MyStr => str);" },
    .{ .kind = .ForwardAsMut, .category = .Conversion, .target_trait = "AsMut", .summary = "Forward AsMut<T> through an inner field's AsMut", .example = "forward_as_mut!(MyBuf => [u8]);" },
    .{ .kind = .ImplDeref, .category = .Deref, .target_trait = "Deref", .summary = "Implement Deref directly on a struct field", .example = "impl_deref!(MyBox => Inner);" },
    .{ .kind = .ImplDerefMut, .category = .Deref, .target_trait = "DerefMut", .summary = "Implement DerefMut directly on a struct field", .example = "impl_deref_mut!(MyBox => Inner);" },
    .{ .kind = .ImplDerefAndDerefMut, .category = .Deref, .target_trait = "Deref+DerefMut", .summary = "Implement both Deref and DerefMut directly", .example = "impl_deref_and_deref_mut!(MyBox => Inner);" },
    .{ .kind = .ForwardDeref, .category = .Deref, .target_trait = "Deref", .summary = "Forward Deref through an inner smart pointer", .example = "forward_deref!(MyStr => str);" },
    .{ .kind = .ForwardDerefMut, .category = .Deref, .target_trait = "DerefMut", .summary = "Forward DerefMut through an inner smart pointer", .example = "forward_deref_mut!(MyVec => [u8]);" },
    .{ .kind = .ForwardDerefAndDerefMut, .category = .Deref, .target_trait = "Deref+DerefMut", .summary = "Forward both Deref and DerefMut", .example = "forward_deref_and_deref_mut!(MyVec => [u8]);" },
    .{ .kind = .ImplFrom, .category = .Conversion, .target_trait = "From", .summary = "Implement From<Inner> for a newtype struct", .example = "impl_from!(u64 => UserId);" },
    .{ .kind = .ImplInto, .category = .Conversion, .target_trait = "Into", .summary = "Implement From<Newtype> for Inner", .example = "impl_into!(UserId => u64);" },
    .{ .kind = .ImplFromEnum, .category = .Conversion, .target_trait = "From", .summary = "Implement From<Variant> for an enum", .example = "impl_from_enum!(AppError { Io(io::Error) });" },
    .{ .kind = .ForwardFrom, .category = .Conversion, .target_trait = "From", .summary = "Forward From<A> through intermediate type B", .example = "forward_from!(A => B => C);" },
    .{ .kind = .ImplDisplayEnum, .category = .Formatting, .target_trait = "Display", .summary = "Implement Display for enum variants concisely", .example = "impl_display_enum!(Err { NotFound => \"not found\" });" },
    .{ .kind = .ForwardDisplay, .category = .Formatting, .target_trait = "Display", .summary = "Forward Display to an inner field", .example = "forward_display!(MyStr);" },
    .{ .kind = .ForwardFmt, .category = .Formatting, .target_trait = "core::fmt::*", .summary = "Forward any combination of core::fmt traits", .example = "forward_fmt!(Hex => LowerHex, UpperHex);" },
    .{ .kind = .ImplError, .category = .Error, .target_trait = "Error", .summary = "Implement std::error::Error with optional source()", .example = "impl_error!(AppError);" },
    .{ .kind = .ImplFromStr, .category = .Parsing, .target_trait = "FromStr", .summary = "Implement FromStr for unit enums", .example = "impl_from_str!(Method { \"GET\" => Get });" },
    .{ .kind = .ForwardFromStr, .category = .Parsing, .target_trait = "FromStr", .summary = "Forward FromStr to an inner newtype field", .example = "forward_from_str!(Port => u16);" },
    .{ .kind = .ImplIntoIterator, .category = .Iteration, .target_trait = "IntoIterator", .summary = "Implement IntoIterator forwarding to inner collection", .example = "impl_into_iterator!(MyList => u8);" },
    .{ .kind = .ForwardIterator, .category = .Iteration, .target_trait = "Iterator", .summary = "Forward Iterator/DoubleEnded/ExactSize/Fused traits", .example = "forward_iterator!(MyIter => u8);" },
};

/// Look up documentation for a `MacroKind`.
pub fn lookupMacroDoc(kind: MacroKind): MacroDocEntry? {
    for (entry of MACRO_CATALOG) {
        if (entry.kind == kind) return entry;
    }
    return null;
}

/// Count how many macros belong to a given `MacroCategory`.
pub fn countMacrosInCategory(cat: MacroCategory): usize {
    let n: usize = 0;
    for (entry of MACRO_CATALOG) {
        if (entry.category == cat) n += 1;
    }
    return n;
}

/// Suggest the best `MacroKind` for implementing a given Rust trait name (e.g. `"Deref"`, `"Display"`).
pub fn suggestMacroForTrait(trait_name: []const u8): MacroKind? {
    for (entry of MACRO_CATALOG) {
        if (std.mem.eql(u8, entry.target_trait, trait_name)) return entry.kind;
    }
    return null;
}

/// Render a Markdown reference table of all macros in `MACRO_CATALOG`.
pub fn formatCatalogMarkdown(allocator: std.mem.Allocator): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "| Macro | Category | Trait | Summary |\n|---|---|---|---|\n");
    for (entry of MACRO_CATALOG) {
        const line = try std.fmt.allocPrint(
            allocator,
            "| `{s}!` | {s} | `{s}` | {s} |\n",
            .{ entry.kind.macroName(), entry.category.label(), entry.target_trait, entry.summary },
        );
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }
    return try out.toOwnedSlice(allocator);
}
