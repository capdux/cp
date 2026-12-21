// impl_more::deref — Code generators for impl_deref!, impl_deref_mut!, forward_deref!, forward_deref_mut!
const std = @import("std");
import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Specification for generating `Deref` and `DerefMut` implementations (`src/deref.rs`).
pub struct DerefSpec {
    pub ty: TypeSpec,
    pub field: FieldSelector,
    pub target_type: []const u8,
    pub forward_via_deref: bool = false,
    pub include_mut: bool = false,

    pub static fn direct(ty: TypeSpec, field: FieldSelector, target_type: []const u8): DerefSpec {
        return .{
            .ty = ty,
            .field = field,
            .target_type = target_type,
            .forward_via_deref = false,
            .include_mut = false,
        };
    }

    pub static fn forwarded(ty: TypeSpec, field: FieldSelector, target_type: []const u8): DerefSpec {
        return .{
            .ty = ty,
            .field = field,
            .target_type = target_type,
            .forward_via_deref = true,
            .include_mut = false,
        };
    }

    pub fn withMut(): DerefSpec {
        return .{
            .ty = _.ty,
            .field = _.field,
            .target_type = _.target_type,
            .forward_via_deref = _.forward_via_deref,
            .include_mut = true,
        };
    }
}

/// Generate `impl core::ops::Deref for Type` (`impl_deref!` / `forward_deref!`).
pub fn genDeref(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8 {
    if (spec.target_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const expr = if (spec.forward_via_deref)
        try std.fmt.allocPrint(allocator, "::core::ops::Deref::deref(&{s})", .{access})
    else
        try std.fmt.allocPrint(allocator, "&{s}", .{access});
    defer { unsafe { allocator.free(expr); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    type Target = {s};\n\n    fn deref(&self) -> &Self::Target {{\n        {s}\n    }}\n",
        .{ spec.target_type, expr },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.ty, "::core::ops::Deref", body);
}

/// Generate `impl core::ops::DerefMut for Type` (`impl_deref_mut!` / `forward_deref_mut!`).
pub fn genDerefMut(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8 {
    if (spec.target_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const expr = if (spec.forward_via_deref)
        try std.fmt.allocPrint(allocator, "::core::ops::DerefMut::deref_mut(&mut {s})", .{access})
    else
        try std.fmt.allocPrint(allocator, "&mut {s}", .{access});
    defer { unsafe { allocator.free(expr); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn deref_mut(&mut self) -> &mut Self::Target {{\n        {s}\n    }}\n",
        .{expr},
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.ty, "::core::ops::DerefMut", body);
}

/// Generate `Deref` and optionally `DerefMut` (`impl_deref_and_deref_mut!` / `forward_deref_and_deref_mut!`).
pub fn genDerefBundle(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8 {
    const deref_code = try genDeref(allocator, spec);
    if (!spec.include_mut) return deref_code;
    defer { unsafe { allocator.free(deref_code); } }
    const mut_code = try genDerefMut(allocator, spec);
    defer { unsafe { allocator.free(mut_code); } }
    return try std.fmt.allocPrint(allocator, "{s}\n{s}", .{ deref_code, mut_code });
}

/// Generate `impl core::borrow::Borrow<Target>` and optionally `BorrowMut<Target>` for a newtype.
pub fn genBorrow(allocator: std.mem.Allocator, spec: DerefSpec): ![]u8 {
    if (spec.target_type.len == 0) return ImplMoreError.EmptyTypeName;
    const access = try spec.field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }

    const trait_path = try std.fmt.allocPrint(allocator, "::core::borrow::Borrow<{s}>", .{spec.target_type});
    defer { unsafe { allocator.free(trait_path); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn borrow(&self) -> &{s} {{\n        &{s}\n    }}\n",
        .{ spec.target_type, access },
    );
    defer { unsafe { allocator.free(body); } }

    return try renderImplBlock(allocator, spec.ty, trait_path, body);
}
