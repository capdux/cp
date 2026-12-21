// impl_more::as_ref — Code generators for impl_as_ref!, impl_as_mut!, forward_as_ref!, forward_as_mut!
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Specification for generating `AsRef<Target>` / `AsMut<Target>` implementations.
pub struct AsRefSpec {
    pub ty: TypeSpec,
    pub field: FieldSelector,
    pub target_type: []const u8,
    pub forward_via_trait: bool = false,
    pub also_as_mut: bool = false,

    pub static fn direct(ty: TypeSpec, field: FieldSelector, target_type: []const u8): AsRefSpec {
        return .{
            .ty = ty,
            .field = field,
            .target_type = target_type,
            .forward_via_trait = false,
            .also_as_mut = false,
        };
    }

    pub static fn forwarded(ty: TypeSpec, field: FieldSelector, target_type: []const u8): AsRefSpec {
        return .{
            .ty = ty,
            .field = field,
            .target_type = target_type,
            .forward_via_trait = true,
            .also_as_mut = false,
        };
    }

    pub fn withAsMut(): AsRefSpec {
        return .{
            .ty = _.ty,
            .field = _.field,
            .target_type = _.target_type,
            .forward_via_trait = _.forward_via_trait,
            .also_as_mut = true,
        };
    }
}

/// Generate `impl core::convert::AsRef<Target> for Type` (`impl_as_ref!` / `forward_as_ref!`).
pub fn genAsRef(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8 {
    if (spec.target_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::AsRef<{s}>", .{spec.target_type});
    defer { unsafe { allocator.free(trait_path); } }

    const expr = if (spec.forward_via_trait)
        try std.fmt.allocPrint(allocator, "::core::convert::AsRef::as_ref(&{s})", .{access})
    else
        try std.fmt.allocPrint(allocator, "&{s}", .{access});
    defer { unsafe { allocator.free(expr); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn as_ref(&self) -> &{s} {{\n        {s}\n    }}\n",
        .{ spec.target_type, expr },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.ty, trait_path, body);
}

/// Generate `impl core::convert::AsMut<Target> for Type` (`impl_as_mut!` / `forward_as_mut!`).
pub fn genAsMut(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8 {
    if (spec.target_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::AsMut<{s}>", .{spec.target_type});
    defer { unsafe { allocator.free(trait_path); } }

    const expr = if (spec.forward_via_trait)
        try std.fmt.allocPrint(allocator, "::core::convert::AsMut::as_mut(&mut {s})", .{access})
    else
        try std.fmt.allocPrint(allocator, "&mut {s}", .{access});
    defer { unsafe { allocator.free(expr); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn as_mut(&mut self) -> &mut {s} {{\n        {s}\n    }}\n",
        .{ spec.target_type, expr },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.ty, trait_path, body);
}

/// Generate both `AsRef` and (if `spec.also_as_mut`) `AsMut` implementations.
pub fn genAsRefBundle(allocator: std.mem.Allocator, spec: AsRefSpec): ![]u8 {
    const ref_impl = try genAsRef(allocator, spec);
    if (!spec.also_as_mut) return ref_impl;
    defer { unsafe { allocator.free(ref_impl); } }
    const mut_impl = try genAsMut(allocator, spec);
    defer { unsafe { allocator.free(mut_impl); } }
    return try std.fmt.allocPrint(allocator, "{s}\n{s}", .{ ref_impl, mut_impl });
}

/// Generate `AsRef` for multiple target types on a single wrapper type (e.g. `str`, `[u8]`, `Path`).
pub fn genMultiAsRef(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    targets: []const []const u8,
    forward_via_trait: bool,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < targets.len) : (i += 1) {
        if (i > 0) try out.appendByte('\n');
        const spec = AsRefSpec{
            .ty = ty,
            .field = field,
            .target_type = targets[i],
            .forward_via_trait = forward_via_trait,
        };
        const part = try genAsRef(allocator, spec);
        defer { unsafe { allocator.free(part); } }
        try out.appendSlice(part);
    }
    return try out.toOwnedSlice();
}
