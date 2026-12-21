// impl_more::from — Code generators for impl_from!, impl_into!, and impl_from_enum! (src/from.rs & src/enum_from.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Specification for generating `From<Source> for Target` on a newtype struct.
pub struct FromNewtypeSpec {
    pub target: TypeSpec,
    pub source_type: []const u8,
    pub field_name: ([]const u8)? = null, // null -> tuple struct `Self(val)`, non-null -> `Self { field: val }`
    pub convert_via_into: bool = false,
}

/// Variant specification for `impl_from_enum!` (`From<Inner> for Enum`).
pub struct EnumFromVariant {
    pub variant_name: []const u8,
    pub source_type: []const u8,
    pub convert_via_into: bool = false,
}

/// Generate `impl From<Source> for Newtype` (`impl_from!`).
pub fn genFromNewtype(allocator: std.mem.Allocator, spec: FromNewtypeSpec): ![]u8 {
    if (spec.source_type.len == 0) return ImplMoreError.EmptyTypeName;
    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::From<{s}>", .{spec.source_type});
    defer { unsafe { allocator.free(trait_path); } }

    const val_expr: []const u8 = if (spec.convert_via_into) "::core::convert::Into::into(val)" else "val";
    const ctor = if (fname := spec.field_name)
        try std.fmt.allocPrint(allocator, "Self {{ {s}: {s} }}", .{ fname, val_expr })
    else
        try std.fmt.allocPrint(allocator, "Self({s})", .{val_expr});
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn from(val: {s}) -> Self {{\n        {s}\n    }}\n",
        .{ spec.source_type, ctor },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.target, trait_path, body);
}

/// Generate `impl From<Newtype> for Inner` (unwrapping `impl_into!`).
pub fn genIntoInner(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector, inner_type: []const u8): ![]u8 {
    if (inner_type.len == 0) return ImplMoreError.EmptyTypeName;
    const full_ty = try ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const impl_gen = try ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const where_cl = try ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }

    return try std.fmt.allocPrint(
        allocator,
        "impl{s} ::core::convert::From<{s}> for {s}{s} {{\n    fn from(val: {s}) -> Self {{\n        val.{s}\n    }}\n}}\n",
        .{ impl_gen, full_ty, inner_type, where_cl, full_ty, member },
    );
}

/// Generate `impl From<VariantType> for EnumType` for every variant in `variants` (`impl_from_enum!`).
pub fn genFromEnumVariants(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const EnumFromVariant,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < variants.len) : (i += 1) {
        if (i > 0) try out.appendByte('\n');
        const v = variants[i];
        if (v.source_type.len == 0 or v.variant_name.len == 0) return ImplMoreError.EmptyTypeName;
        const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::From<{s}>", .{v.source_type});
        defer { unsafe { allocator.free(trait_path); } }

        const expr: []const u8 = if (v.convert_via_into) "::core::convert::Into::into(val)" else "val";
        const body = try std.fmt.allocPrint(
            allocator,
            "    fn from(val: {s}) -> Self {{\n        Self::{s}({s})\n    }}\n",
            .{ v.source_type, v.variant_name, expr },
        );
        defer { unsafe { allocator.free(body); } }

        const block = try renderImplBlock(allocator, enum_ty, trait_path, body);
        defer { unsafe { allocator.free(block); } }
        try out.appendSlice(block);
    }
    return try out.toOwnedSlice();
}

/// Generate `impl From<Source> for Target` forwarding through an intermediate type (`forward_from!`).
pub fn genForwardFrom(
    allocator: std.mem.Allocator,
    target: TypeSpec,
    source_type: []const u8,
    intermediate_type: []const u8,
): ![]u8 {
    if (source_type.len == 0 or intermediate_type.len == 0) return ImplMoreError.EmptyTypeName;
    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::From<{s}>", .{source_type});
    defer { unsafe { allocator.free(trait_path); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn from(val: {s}) -> Self {{\n        Self::from(<{s} as ::core::convert::From<{s}>>::from(val))\n    }}\n",
        .{ source_type, intermediate_type, source_type },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, target, trait_path, body);
}
