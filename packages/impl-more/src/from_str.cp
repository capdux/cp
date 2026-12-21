// impl_more::from_str — Code generators for impl_from_str! and forward_from_str! (src/from_str.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// String-to-variant mapping entry for `impl_from_str!` on an enum.
pub struct FromStrArm {
    pub literal: []const u8,
    pub variant_name: []const u8,
}

/// Generate `impl core::str::FromStr for Enum` with exact or ASCII case-insensitive matching.
pub fn genFromStrEnum(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    err_type: []const u8,
    err_expr: []const u8,
    arms: []const FromStrArm,
    case_insensitive: bool,
): ![]u8 {
    if (arms.len == 0) return ImplMoreError.EmptyVariantList;
    if (err_type.len == 0) return ImplMoreError.EmptyTypeName;

    let body = OwnedBytes.init(allocator);

    const hdr = try std.fmt.allocPrint(
        allocator,
        "    type Err = {s};\n\n    fn from_str(s: &str) -> ::core::result::Result<Self, Self::Err> {{\n",
        .{err_type},
    );
    defer { unsafe { allocator.free(hdr); } }
    try body.appendSlice(hdr);

    if (case_insensitive) {
        let i: usize = 0;
        while (i < arms.len) : (i += 1) {
            const kw: []const u8 = if (i == 0) "if" else "} else if";
            const branch = try std.fmt.allocPrint(
                allocator,
                "        {s} s.eq_ignore_ascii_case(\"{s}\") {{\n            ::core::result::Result::Ok(Self::{s})\n",
                .{ kw, arms[i].literal, arms[i].variant_name },
            );
            defer { unsafe { allocator.free(branch); } }
            try body.appendSlice(branch);
        }
        const tail = try std.fmt.allocPrint(
            allocator,
            "        }} else {{\n            ::core::result::Result::Err({s})\n        }}\n    }}\n",
            .{err_expr},
        );
        defer { unsafe { allocator.free(tail); } }
        try body.appendSlice(tail);
    } else {
        try body.appendSlice("        match s {\n");
        for (arm of arms) {
            const line = try std.fmt.allocPrint(
                allocator,
                "            \"{s}\" => ::core::result::Result::Ok(Self::{s}),\n",
                .{ arm.literal, arm.variant_name },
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
    }

    return try renderImplBlock(allocator, enum_ty, "::core::str::FromStr", body.items);
}

/// Generate `impl core::str::FromStr for Newtype` forwarding to an inner type's `FromStr`.
pub fn genForwardFromStr(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    inner_type: []const u8,
    field_name: ([]const u8)?,
): ![]u8 {
    if (inner_type.len == 0) return ImplMoreError.EmptyTypeName;
    const ctor = if (fname := field_name)
        try std.fmt.allocPrint(allocator, "Self {{ {s}: val }}", .{fname})
    else
        try unsafe { allocator.dupe(u8, "Self(val)") };
    defer { unsafe { allocator.free(ctor); } }

    const body = try std.fmt.allocPrint(
        allocator,
        "    type Err = <{s} as ::core::str::FromStr>::Err;\n\n    fn from_str(s: &str) -> ::core::result::Result<Self, Self::Err> {{\n        ::core::str::FromStr::from_str(s).map(|val| {s})\n    }}\n",
        .{ inner_type, ctor },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::str::FromStr", body);
}
