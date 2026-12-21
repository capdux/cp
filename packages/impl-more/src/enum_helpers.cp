// impl_more::enum_helpers — Enum predicate (is_*), accessor (as_*), unwrap (into_*) & ALL/COUNT generators
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { upperCamelToSnake } from "./format_spec.cp";
import { ImplMoreError, TypeSpec } from "./generics.cp";

/// Variant metadata used for generating ergonomic enum helper methods.
pub struct EnumVariantInfo {
    pub name: []const u8,
    pub payload_type: ([]const u8)? = null, // null for unit variant, non-null for single-field tuple variant

    pub static fn unit(name: []const u8): EnumVariantInfo {
        return .{ .name = name, .payload_type = null };
    }

    pub static fn tuple(name: []const u8, payload_ty: []const u8): EnumVariantInfo {
        return .{ .name = name, .payload_type = payload_ty };
    }
}

/// Generate `pub fn is_<variant>(&self) -> bool` predicate methods for every variant in `variants`.
pub fn genEnumIsPredicates(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumVariantInfo,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    try enum_ty.validate();
    const impl_gen = try enum_ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const full_ty = try enum_ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try enum_ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    let body = OwnedBytes.init(allocator);

    for (v of variants) {
        const snake = try upperCamelToSnake(allocator, v.name);
        defer { unsafe { allocator.free(snake); } }
        const pat_suffix: []const u8 = if (v.payload_type != null) "(_)" else "";
        const m = try std.fmt.allocPrint(
            allocator,
            "    pub fn is_{s}(&self) -> bool {{\n        ::core::matches!(self, Self::{s}{s})\n    }}\n\n",
            .{ snake, v.name, pat_suffix },
        );
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }

    return try std.fmt.allocPrint(
        allocator,
        "impl{s} {s}{s} {{\n{s}}}\n",
        .{ impl_gen, full_ty, where_cl, body.items },
    );
}

/// Generate `pub fn as_<variant>(&self) -> Option<&T>` and `pub fn into_<variant>(self) -> Option<T>`
/// accessors for every tuple variant in `variants`.
pub fn genEnumAccessors(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumVariantInfo,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    try enum_ty.validate();
    const impl_gen = try enum_ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const full_ty = try enum_ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try enum_ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    let body = OwnedBytes.init(allocator);

    for (v of variants) {
        const pty = v.payload_type orelse continue;
        const snake = try upperCamelToSnake(allocator, v.name);
        defer { unsafe { allocator.free(snake); } }

        const as_fn = try std.fmt.allocPrint(
            allocator,
            \\    pub fn as_{s}(&self) -> ::core::option::Option<&{s}> {{
            \\        match self {{
            \\            Self::{s}(v) => ::core::option::Option::Some(v),
            \\            _ => ::core::option::Option::None,
            \\        }}
            \\    }}
            \\
            \\
            ,
            .{ snake, pty, v.name },
        );
        defer { unsafe { allocator.free(as_fn); } }
        try body.appendSlice(as_fn);

        const into_fn = try std.fmt.allocPrint(
            allocator,
            \\    pub fn into_{s}(self) -> ::core::option::Option<{s}> {{
            \\        match self {{
            \\            Self::{s}(v) => ::core::option::Option::Some(v),
            \\            _ => ::core::option::Option::None,
            \\        }}
            \\    }}
            \\
            \\
            ,
            .{ snake, pty, v.name },
        );
        defer { unsafe { allocator.free(into_fn); } }
        try body.appendSlice(into_fn);
    }

    return try std.fmt.allocPrint(
        allocator,
        "impl{s} {s}{s} {{\n{s}}}\n",
        .{ impl_gen, full_ty, where_cl, body.items },
    );
}

/// Generate `pub const COUNT: usize` and `pub const ALL: [Self; N]` for a unit enum.
pub fn genEnumAllAndCount(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumVariantInfo,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    try enum_ty.validate();
    const full_ty = try enum_ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }

    let list = OwnedBytes.init(allocator);
    for (v of variants) {
        const item = try std.fmt.allocPrint(allocator, "        Self::{s},\n", .{v.name});
        defer { unsafe { allocator.free(item); } }
        try list.appendSlice(item);
    }

    return try std.fmt.allocPrint(
        allocator,
        \\impl {s} {{
        \\    pub const COUNT: usize = {d};
        \\    pub const ALL: [Self; {d}] = [
        \\{s}    ];
        \\}}
        \\
        ,
        .{ full_ty, variants.len, variants.len, list.items },
    );
}

/// Generate `pub const fn as_str(&self) -> &'static str` returning the snake_case name of each variant.
pub fn genEnumAsStr(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumVariantInfo,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    try enum_ty.validate();
    const impl_gen = try enum_ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const full_ty = try enum_ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try enum_ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    let arms = OwnedBytes.init(allocator);
    for (v of variants) {
        const snake = try upperCamelToSnake(allocator, v.name);
        defer { unsafe { allocator.free(snake); } }
        const pat: []const u8 = if (v.payload_type != null) "(_)" else "";
        const line = try std.fmt.allocPrint(allocator, "            Self::{s}{s} => \"{s}\",\n", .{ v.name, pat, snake });
        defer { unsafe { allocator.free(line); } }
        try arms.appendSlice(line);
    }

    return try std.fmt.allocPrint(
        allocator,
        \\impl{s} {s}{s} {{
        \\    pub const fn as_str(&self) -> &'static str {{
        \\        match self {{
        \\{s}        }}
        \\    }}
        \\}}
        \\
        ,
        .{ impl_gen, full_ty, where_cl, arms.items },
    );
}

/// Generate `pub const fn discriminant_index(&self) -> usize` returning the 0-based variant ordinal.
pub fn genEnumDiscriminantIndex(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumVariantInfo,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    try enum_ty.validate();
    const impl_gen = try enum_ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const full_ty = try enum_ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try enum_ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    let arms = OwnedBytes.init(allocator);
    let idx: usize = 0;
    while (idx < variants.len) : (idx += 1) {
        const v = variants[idx];
        const pat: []const u8 = if (v.payload_type != null) "(_)" else "";
        const line = try std.fmt.allocPrint(allocator, "            Self::{s}{s} => {d},\n", .{ v.name, pat, idx });
        defer { unsafe { allocator.free(line); } }
        try arms.appendSlice(line);
    }

    return try std.fmt.allocPrint(
        allocator,
        \\impl{s} {s}{s} {{
        \\    pub const fn discriminant_index(&self) -> usize {{
        \\        match self {{
        \\{s}        }}
        \\    }}
        \\}}
        \\
        ,
        .{ impl_gen, full_ty, where_cl, arms.items },
    );
}
