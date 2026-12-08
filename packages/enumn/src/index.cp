// Source: crates.io/enumn@0.1.14 (https://github.com/dtolnay/enumn, MIT OR Apache-2.0) | Upstream LOC: 207 -> CP LOC: 177 (85.5%)
// Safe integer-to-enum conversion (`fromInt`, `fromIntGeneric`) and `#[derive(enumn::N)]` code generator.

const std = @import("std");

pub const EnumnError = error{
    NotAnEnum,
    VariantWithDataNotSupported,
    OutOfMemory,
};

/// Convert an integer discriminant to a Zig/CP unit enum `E`, returning `null` if no variant matches (mirrors `E::n(val)`).
pub fn fromInt(comptime E: type, value: anytype): E? {
    return std.enums.fromInt(E, value);
}

/// Convert an enum value to its signed 64-bit integer discriminant.
pub fn toI64(comptime E: type, variant: E): i64 {
    return @intCast(@intFromEnum(variant));
}

/// Return true if `value` corresponds to a valid variant discriminant of unit enum `E`.
pub fn isValidDiscriminant(comptime E: type, value: i128): bool {
    return fromInt(E, value) != null;
}

/// Supported primitive integer `#[repr(...)]` types recognized by `enumn`.
pub fn isValidReprType(name: []const u8): bool {
    const valid: [12][]const u8 = .{
        "u8", "u16", "u32", "u64", "u128", "usize",
        "i8", "i16", "i32", "i64", "i128", "isize",
    };
    let i: usize = 0;
    while (i < valid.len) {
        if (std.mem.eql(u8, name, valid[i])) return true;
        i += 1;
    }
    return false;
}

/// Descriptor for a single enum variant used by `deriveN`.
pub struct VariantDecl {
    pub name: []const u8,
    pub discriminant: i64?,
    pub has_data: bool,

    pub static fn unit(name: []const u8): VariantDecl {
        return VariantDecl{ .name = name, .discriminant = null, .has_data = false };
    }

    pub static fn withValue(name: []const u8, disc: i64): VariantDecl {
        return VariantDecl{ .name = name, .discriminant = disc, .has_data = false };
    }

    pub static fn withData(name: []const u8): VariantDecl {
        return VariantDecl{ .name = name, .discriminant = null, .has_data = true };
    }
}

/// Enum specification for `#[derive(enumn::N)]` code generation.
pub struct EnumDecl {
    pub ident: []const u8,
    pub repr: ([]const u8)?,
    pub variants: []const VariantDecl,

    pub static fn init(ident: []const u8, repr: ([]const u8)?, variants: []const VariantDecl): EnumDecl {
        return EnumDecl{ .ident = ident, .repr = repr, .variants = variants };
    }

    /// Resolve the effective integer repr type (explicit `#[repr(T)]` if valid, else `"i64"`).
    pub fn effectiveRepr(): []const u8 {
        if (r := _.repr) {
            if (isValidReprType(r)) return r;
        }
        return "i64";
    }

    pub fn hasExplicitRepr(): bool {
        if (r := _.repr) return isValidReprType(r);
        return false;
    }
}

/// Generate the `impl <Enum> { pub fn n(...) -> Option<Self> { ... } }` block matching upstream `enumn::derive`.
pub fn deriveN(allocator: std.mem.Allocator, decl: EnumDecl): ![]u8 {
    let i: usize = 0;
    while (i < decl.variants.len) {
        if (decl.variants[i].has_data) return EnumnError.VariantWithDataNotSupported;
        i += 1;
    }

    const eff_repr = decl.effectiveRepr();
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const hdr = try std.fmt.allocPrint(allocator, "impl {s} {{\n", .{decl.ident});
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);

    if (decl.hasExplicitRepr()) {
        const sig = try std.fmt.allocPrint(allocator, "    pub fn n(value: {s}) -> Option<Self> {{\n", .{eff_repr});
        defer allocator.free(sig);
        try out.appendSlice(allocator, sig);
    } else {
        try out.appendSlice(allocator, "    pub fn n<REPR: Into<i64>>(value: REPR) -> Option<Self> {\n");
    }

    try out.appendSlice(allocator, "        #[allow(non_camel_case_types)]\n        struct discriminant;\n        #[allow(non_upper_case_globals)]\n        impl discriminant {\n");
    let j: usize = 0;
    while (j < decl.variants.len) {
        const vname = decl.variants[j].name;
        const cdef = try std.fmt.allocPrint(
            allocator,
            "            const {s}: {s} = {s}::{s} as {s};\n",
            .{ vname, eff_repr, decl.ident, vname, eff_repr },
        );
        defer allocator.free(cdef);
        try out.appendSlice(allocator, cdef);
        j += 1;
    }
    try out.appendSlice(allocator, "        }\n");

    if (decl.hasExplicitRepr()) {
        try out.appendSlice(allocator, "        match value {\n");
    } else {
        try out.appendSlice(allocator, "        match <REPR as Into<i64>>::into(value) {\n");
    }

    let k: usize = 0;
    while (k < decl.variants.len) {
        const vname = decl.variants[k].name;
        const arm = try std.fmt.allocPrint(
            allocator,
            "            discriminant::{s} => Some({s}::{s}),\n",
            .{ vname, decl.ident, vname },
        );
        defer allocator.free(arm);
        try out.appendSlice(allocator, arm);
        k += 1;
    }
    try out.appendSlice(allocator, "            _ => None,\n        }\n    }\n}");
    return out.toOwnedSlice(allocator);
}

/// Resolve runtime discriminant values (auto-incrementing from 0 or from explicit discriminants).
pub fn resolveDiscriminant(decl: EnumDecl, target_value: i64): ([]const u8)? {
    let next_val: i64 = 0;
    let i: usize = 0;
    while (i < decl.variants.len) {
        const v = decl.variants[i];
        const cur = v.discriminant orelse next_val;
        if (cur == target_value) return v.name;
        next_val = cur + 1;
        i += 1;
    }
    return null;
}

/// Count the number of unit variants in `decl`.
pub fn variantCount(decl: EnumDecl): usize {
    return decl.variants.len;
}

/// Convert an integer discriminant to `E`, returning `fallback` when out of range.
pub fn fromIntOr(comptime E: type, value: anytype, fallback: E): E {
    return std.enums.fromInt(E, value) orelse fallback;
}

/// Return true if `decl` contains any variant carrying payload data (unsupported by `enumn`).
pub fn hasDataVariants(decl: EnumDecl): bool {
    let i: usize = 0;
    while (i < decl.variants.len) {
        if (decl.variants[i].has_data) return true;
        i += 1;
    }
    return false;
}
