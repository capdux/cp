// impl_more::try_from — Code generators for TryFrom (integer discriminant enums & validated newtypes)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Discriminant-to-variant mapping arm for `TryFrom<Int> for Enum`.
pub struct TryFromIntArm {
    pub value: i64,
    pub variant_name: []const u8,
}

/// Generate `impl core::convert::TryFrom<IntType> for Enum` mapping integer discriminants to unit variants.
pub fn genTryFromIntEnum(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    int_type: []const u8,
    err_type: []const u8,
    err_expr: []const u8,
    arms: []const TryFromIntArm,
): ![]u8 {
    if (arms.len == 0) return ImplMoreError.EmptyVariantList;
    if (int_type.len == 0 or err_type.len == 0) return ImplMoreError.EmptyTypeName;

    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::TryFrom<{s}>", .{int_type});
    defer { unsafe { allocator.free(trait_path); } }

    let body = OwnedBytes.init(allocator);

    const hdr = try std.fmt.allocPrint(
        allocator,
        "    type Error = {s};\n\n    fn try_from(val: {s}) -> ::core::result::Result<Self, Self::Error> {{\n        match val {{\n",
        .{ err_type, int_type },
    );
    defer { unsafe { allocator.free(hdr); } }
    try body.appendSlice(hdr);

    for (arm of arms) {
        const line = try std.fmt.allocPrint(
            allocator,
            "            {d} => ::core::result::Result::Ok(Self::{s}),\n",
            .{ arm.value, arm.variant_name },
        );
        defer { unsafe { allocator.free(line); } }
        try body.appendSlice(line);
    }

    const tail = try std.fmt.allocPrint(
        allocator,
        "            _ => ::core::result::Result::Err({s}),\n        }}\n    }}\n",
        .{err_expr},
    );
    defer { unsafe { allocator.free(tail); } }
    try body.appendSlice(tail);

    return try renderImplBlock(allocator, enum_ty, trait_path, body.items);
}

/// Generate `impl TryFrom<IntType> for BoundedNewtype` checking `min <= val && val <= max`.
pub fn genTryFromBoundedRange(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    int_type: []const u8,
    min_val: i64,
    max_val: i64,
    err_type: []const u8,
    err_expr: []const u8,
): ![]u8 {
    if (int_type.len == 0 or err_type.len == 0) return ImplMoreError.EmptyTypeName;
    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::TryFrom<{s}>", .{int_type});
    defer { unsafe { allocator.free(trait_path); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    type Error = {s};
        \\
        \\    fn try_from(val: {s}) -> ::core::result::Result<Self, Self::Error> {{
        \\        if ({d}..={d}).contains(&val) {{
        \\            ::core::result::Result::Ok(Self(val))
        \\        }} else {{
        \\            ::core::result::Result::Err({s})
        \\        }}
        \\    }}
        \\
        ,
        .{ err_type, int_type, min_val, max_val, err_expr },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}

/// Generate `impl TryFrom<Source> for Newtype` forwarding validation to an inner type's `TryFrom`.
pub fn genForwardTryFrom(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    source_type: []const u8,
    inner_type: []const u8,
    field_name: ([]const u8)?,
): ![]u8 {
    if (source_type.len == 0 or inner_type.len == 0) return ImplMoreError.EmptyTypeName;
    const trait_path = try std.fmt.allocPrint(allocator, "::core::convert::TryFrom<{s}>", .{source_type});
    defer { unsafe { allocator.free(trait_path); } }

    const ctor = if (fname := field_name)
        try std.fmt.allocPrint(allocator, "Self {{ {s}: inner }}", .{fname})
    else
        try unsafe { allocator.dupe(u8, "Self(inner)") };
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        \\    type Error = <{s} as ::core::convert::TryFrom<{s}>>::Error;
        \\
        \\    fn try_from(val: {s}) -> ::core::result::Result<Self, Self::Error> {{
        \\        <{s} as ::core::convert::TryFrom<{s}>>::try_from(val).map(|inner| {s})
        \\    }}
        \\
        ,
        .{ inner_type, source_type, source_type, inner_type, source_type, ctor },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, trait_path, body);
}
