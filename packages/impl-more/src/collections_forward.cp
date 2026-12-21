// impl_more::collections_forward — Code generators for FromIterator, Extend & inherent collection delegators
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Generate `impl core::iter::FromIterator<Item> for Wrapper` building the inner collection.
pub fn genForwardFromIterator(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    item_type: []const u8,
    field_name: ([]const u8)?,
): ![]u8 {
    if (item_type.len == 0) return ImplMoreError.EmptyTypeName;
    const trait_path = try std.fmt.allocPrint(allocator, "::core::iter::FromIterator<{s}>", .{item_type});
    defer { unsafe { allocator.free(trait_path); } }

    const ctor = if (fname := field_name)
        try std.fmt.allocPrint(allocator, "Self {{ {s}: ::core::iter::FromIterator::from_iter(iter) }}", .{fname})
    else
        try unsafe { allocator.dupe(u8, "Self(::core::iter::FromIterator::from_iter(iter))") };
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn from_iter<I: ::core::iter::IntoIterator<Item = {s}>>(iter: I) -> Self {{
        \\        {s}
        \\    }}
        \\
        ,
        .{ item_type, ctor },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}

/// Generate `impl core::iter::Extend<Item> for Wrapper` forwarding `extend` to `field`.
pub fn genForwardExtend(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    item_type: []const u8,
): ![]u8 {
    if (item_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }
    const trait_path = try std.fmt.allocPrint(allocator, "::core::iter::Extend<{s}>", .{item_type});
    defer { unsafe { allocator.free(trait_path); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn extend<I: ::core::iter::IntoIterator<Item = {s}>>(&mut self, iter: I) {{
        \\        ::core::iter::Extend::extend(&mut {s}, iter);
        \\    }}
        \\
        ,
        .{ item_type, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}

/// Options controlling which inherent collection methods to forward.
pub struct CollectionDelegationOpts {
    pub delegate_len: bool = true,
    pub delegate_is_empty: bool = true,
    pub delegate_clear: bool = true,
    pub delegate_capacity: bool = false,
    pub delegate_reserve: bool = false,
    pub delegate_shrink_to_fit: bool = false,

    pub static fn vecDefaults(): CollectionDelegationOpts {
        return .{
            .delegate_len = true,
            .delegate_is_empty = true,
            .delegate_clear = true,
            .delegate_capacity = true,
            .delegate_reserve = true,
            .delegate_shrink_to_fit = true,
        };
    }

    pub static fn sliceDefaults(): CollectionDelegationOpts {
        return .{
            .delegate_len = true,
            .delegate_is_empty = true,
            .delegate_clear = false,
            .delegate_capacity = false,
            .delegate_reserve = false,
            .delegate_shrink_to_fit = false,
        };
    }
}

/// Generate an inherent `impl Type { pub fn len(&self) ... }` block delegating common collection methods.
pub fn genCollectionInherentMethods(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    opts: CollectionDelegationOpts,
): ![]u8 {
    try ty.validate();
    const impl_gen = try ty.formatImplGenerics(allocator);
    defer { unsafe { allocator.free(impl_gen); } }
    const full_ty = try ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    let body = OwnedBytes.init(allocator);

    if (opts.delegate_len) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn len(&self) -> usize {{\n        {s}.len()\n    }}\n\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }
    if (opts.delegate_is_empty) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn is_empty(&self) -> bool {{\n        {s}.is_empty()\n    }}\n\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }
    if (opts.delegate_clear) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn clear(&mut self) {{\n        {s}.clear();\n    }}\n\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }
    if (opts.delegate_capacity) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn capacity(&self) -> usize {{\n        {s}.capacity()\n    }}\n\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }
    if (opts.delegate_reserve) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn reserve(&mut self, additional: usize) {{\n        {s}.reserve(additional);\n    }}\n\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }
    if (opts.delegate_shrink_to_fit) {
        const m = try std.fmt.allocPrint(allocator, "    pub fn shrink_to_fit(&mut self) {{\n        {s}.shrink_to_fit();\n    }}\n", .{access});
        defer { unsafe { allocator.free(m); } }
        try body.appendSlice(m);
    }

    return try std.fmt.allocPrint(
        allocator,
        "impl{s} {s}{s} {{\n{s}}}\n",
        .{ impl_gen, full_ty, where_cl, body.items },
    );
}
