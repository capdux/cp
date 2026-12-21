// impl_more::cmp_hash — Code generators for PartialEq, Eq, PartialOrd, Ord, Hash, Clone & Default forwarding
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, TypeSpec, renderImplBlock } from "./generics.cp";

/// Generate `impl core::cmp::PartialEq<Rhs> for Type` forwarding comparison to `field`.
pub fn genForwardPartialEq(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    rhs_type: ([]const u8)?,
): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }

    if (rhs := rhs_type) {
        const trait_path = try std.fmt.allocPrint(allocator, "::core::cmp::PartialEq<{s}>", .{rhs});
        defer { unsafe { allocator.free(trait_path); } }
        const body = try std.fmt.allocPrint(
            allocator,
            "    fn eq(&self, other: &{s}) -> bool {{\n        ::core::cmp::PartialEq::eq(&self.{s}, other)\n    }}\n",
            .{ rhs, member },
        );
        defer { unsafe { allocator.free(body); } }
        return try renderImplBlock(allocator, ty, trait_path, body);
    }

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn eq(&self, other: &Self) -> bool {{\n        ::core::cmp::PartialEq::eq(&self.{s}, &other.{s})\n    }}\n",
        .{ member, member },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::cmp::PartialEq", body);
}

/// Generate `impl core::cmp::Eq for Type`.
pub fn genForwardEq(allocator: std.mem.Allocator, ty: TypeSpec): ![]u8 {
    return try renderImplBlock(allocator, ty, "::core::cmp::Eq", "");
}

/// Generate `impl core::cmp::PartialOrd for Type` forwarding to `field`.
pub fn genForwardPartialOrd(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn partial_cmp(&self, other: &Self) -> ::core::option::Option<::core::cmp::Ordering> {{\n        ::core::cmp::PartialOrd::partial_cmp(&self.{s}, &other.{s})\n    }}\n",
        .{ member, member },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::cmp::PartialOrd", body);
}

/// Generate `impl core::cmp::Ord for Type` forwarding to `field`.
pub fn genForwardOrd(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn cmp(&self, other: &Self) -> ::core::cmp::Ordering {{\n        ::core::cmp::Ord::cmp(&self.{s}, &other.{s})\n    }}\n",
        .{ member, member },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::cmp::Ord", body);
}

/// Generate `impl core::hash::Hash for Type` forwarding to `field`.
pub fn genForwardHash(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const member = try field.formatMember(allocator);
    defer { unsafe { allocator.free(member); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn hash<H: ::core::hash::Hasher>(&self, state: &mut H) {{\n        ::core::hash::Hash::hash(&self.{s}, state);\n    }}\n",
        .{member},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::hash::Hash", body);
}

/// Generate `impl core::default::Default for Type` delegating to `Default::default()` for the inner field.
pub fn genForwardDefault(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const ctor = switch (field) {
        .tuple_index => try unsafe { allocator.dupe(u8, "Self(::core::default::Default::default())") },
        .named => |n| try std.fmt.allocPrint(allocator, "Self {{ {s}: ::core::default::Default::default() }}", .{n}),
    };
    defer { unsafe { allocator.free(ctor); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn default() -> Self {{\n        {s}\n    }}\n",
        .{ctor},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::default::Default", body);
}

/// Generate `impl core::clone::Clone for Type` forwarding to `field.clone()`.
pub fn genForwardClone(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const ctor = switch (field) {
        .tuple_index => |i| try std.fmt.allocPrint(allocator, "Self(::core::clone::Clone::clone(&self.{d}))", .{i}),
        .named => |n| try std.fmt.allocPrint(allocator, "Self {{ {s}: ::core::clone::Clone::clone(&self.{s}) }}", .{ n, n }),
    };
    defer { unsafe { allocator.free(ctor); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn clone(&self) -> Self {{\n        {s}\n    }}\n",
        .{ctor},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::clone::Clone", body);
}

/// Generate a complete ordering + equality + hashing bundle (`PartialEq`, `Eq`, `PartialOrd`, `Ord`, `Hash`).
pub fn genOrdHashBundle(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const p1 = try genForwardPartialEq(allocator, ty, field, null);
    defer { unsafe { allocator.free(p1); } }
    try out.appendSlice(p1);
    try out.appendByte('\n');

    const p2 = try genForwardEq(allocator, ty);
    defer { unsafe { allocator.free(p2); } }
    try out.appendSlice(p2);
    try out.appendByte('\n');

    const p3 = try genForwardPartialOrd(allocator, ty, field);
    defer { unsafe { allocator.free(p3); } }
    try out.appendSlice(p3);
    try out.appendByte('\n');

    const p4 = try genForwardOrd(allocator, ty, field);
    defer { unsafe { allocator.free(p4); } }
    try out.appendSlice(p4);
    try out.appendByte('\n');

    const p5 = try genForwardHash(allocator, ty, field);
    defer { unsafe { allocator.free(p5); } }
    try out.appendSlice(p5);

    return try out.toOwnedSlice();
}
