// Source: crates.io/from_variant@4.0.0 (https://github.com/swc-project/swc.git, Apache-2.0) | Upstream LOC: 89 -> CP LOC: 77 (86.5%)
// Code generator deriving `impl From<VariantType> for EnumName` for single-field tuple enum variants.

const std = @import("std");

pub const FromVariantError = error{
    NotAnEnum,
    VariantMustBeSingleTuple,
    OutOfMemory,
};

/// Single enum variant specification processed by `deriveFromVariant`.
pub struct VariantSpec {
    pub name: []const u8,
    pub field_types: []const []const u8,
    pub is_tuple: bool,
    pub ignore: bool,

    pub static fn init(name: []const u8, field_types: []const []const u8, is_tuple: bool, ignore: bool): VariantSpec {
        return VariantSpec{
            .name = name,
            .field_types = field_types,
            .is_tuple = is_tuple,
            .ignore = ignore,
        };
    }
}

/// Enum declaration input for `#[derive(FromVariant)]`.
pub struct EnumSpec {
    pub ident: []const u8,
    pub generics: []const u8,
    pub variants: []const VariantSpec,

    pub static fn init(ident: []const u8, generics: []const u8, variants: []const VariantSpec): EnumSpec {
        return EnumSpec{
            .ident = ident,
            .generics = generics,
            .variants = variants,
        };
    }
}

/// Return true if an attribute string represents `#[from_variant(ignore)]`.
pub fn isIgnoredAttr(attr_str: []const u8): bool {
    const s = std.mem.trim(u8, attr_str, " \t\n\r");
    return std.mem.indexOf(u8, s, "from_variant") != null and std.mem.indexOf(u8, s, "ignore") != null;
}

/// Generate `impl From<T> for Enum` blocks for every non-ignored single-field tuple variant.
pub fn deriveFromVariant(allocator: std.mem.Allocator, spec: EnumSpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < spec.variants.len) {
        const v = spec.variants[i];
        if (v.ignore) {
            i += 1;
            continue;
        }
        if (!v.is_tuple or v.field_types.len != 1) {
            return FromVariantError.VariantMustBeSingleTuple;
        }
        const vty = v.field_types[0];
        if (out.items.len > 0) try out.appendSlice(allocator, "\n\n");
        const block = try std.fmt.allocPrint(
            allocator,
            "impl{s} From<{s}> for {s}{s} {{\n    fn from(v: {s}) -> Self {{\n        {s}::{s}(v)\n    }}\n}}",
            .{ spec.generics, vty, spec.ident, spec.generics, vty, spec.ident, v.name },
        );
        defer allocator.free(block);
        try out.appendSlice(allocator, block);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}
