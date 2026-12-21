// impl_more::serde_forward — Code generators for Serialize / Deserialize forwarding on newtypes & unit enums
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// String-tagged enum serialization arm (`Variant <-> "wire_name"`).
pub struct SerdeEnumArm {
    pub variant_name: []const u8,
    pub wire_name: []const u8,
}

/// Generate `impl serde::Serialize for Newtype` forwarding directly to the inner field.
pub fn genForwardSerialize(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }
    const body = try std.fmt.allocPrint(
        allocator,
        \\    fn serialize<S>(&self, serializer: S) -> ::core::result::Result<S::Ok, S::Error>
        \\    where
        \\        S: ::serde::Serializer,
        \\    {{
        \\        ::serde::Serialize::serialize(&{s}, serializer)
        \\    }}
        \\
        ,
        .{access},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::serde::Serialize", body);
}

/// Generate `impl<'de> serde::Deserialize<'de> for Newtype` forwarding to the inner type.
pub fn genForwardDeserialize(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    inner_type: []const u8,
    field_name: ([]const u8)?,
): ![]u8 {
    if (inner_type.len == 0) return ImplMoreError.EmptyTypeName;
    try ty.validate();
    const full_ty = try ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    const ctor = if (fname := field_name)
        try std.fmt.allocPrint(allocator, "Self {{ {s}: val }}", .{fname})
    else
        try unsafe { allocator.dupe(u8, "Self(val)") };
    defer { unsafe { allocator.free(ctor); } }

    return try std.fmt.allocPrint(
        allocator,
        \\impl<'de> ::serde::Deserialize<'de> for {s}{s} {{
        \\    fn deserialize<D>(deserializer: D) -> ::core::result::Result<Self, D::Error>
        \\    where
        \\        D: ::serde::Deserializer<'de>,
        \\    {{
        \\        let val = <{s} as ::serde::Deserialize<'de>>::deserialize(deserializer)?;
        \\        ::core::result::Result::Ok({s})
        \\    }}
        \\}}
        \\
        ,
        .{ full_ty, where_cl, inner_type, ctor },
    );
}

/// Generate `impl serde::Serialize for UnitEnum` mapping variants to string literals.
pub fn genSerializeStringEnum(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    arms: []const SerdeEnumArm,
): ![]u8 {
    if (arms.len == 0) return ImplMoreError.EmptyVariantList;
    let body = OwnedBytes.init(allocator);

    try body.appendSlice(\\    fn serialize<S>(&self, serializer: S) -> ::core::result::Result<S::Ok, S::Error>
        \\    where
        \\        S: ::serde::Serializer,
        \\    {
        \\        let s = match self {
        \\
    );
    for (arm of arms) {
        const line = try std.fmt.allocPrint(
            allocator,
            "            Self::{s} => \"{s}\",\n",
            .{ arm.variant_name, arm.wire_name },
        );
        defer { unsafe { allocator.free(line); } }
        try body.appendSlice(line);
    }
    try body.appendSlice(\\        };
        \\        serializer.serialize_str(s)
        \\    }
        \\
    );
    return try renderImplBlock(allocator, enum_ty, "::serde::Serialize", body.items);
}

/// Generate `impl<'de> serde::Deserialize<'de> for UnitEnum` via `FromStr`.
pub fn genDeserializeViaFromStr(allocator: std.mem.Allocator, ty: TypeSpec): ![]u8 {
    try ty.validate();
    const full_ty = try ty.formatFullType(allocator);
    defer { unsafe { allocator.free(full_ty); } }
    const where_cl = try ty.formatWhereClause(allocator);
    defer { unsafe { allocator.free(where_cl); } }

    return try std.fmt.allocPrint(
        allocator,
        \\impl<'de> ::serde::Deserialize<'de> for {s}{s} {{
        \\    fn deserialize<D>(deserializer: D) -> ::core::result::Result<Self, D::Error>
        \\    where
        \\        D: ::serde::Deserializer<'de>,
        \\    {{
        \\        let s = ::std::string::String::deserialize(deserializer)?;
        \\        ::core::str::FromStr::from_str(&s).map_err(::serde::de::Error::custom)
        \\    }}
        \\}}
        \\
        ,
        .{ full_ty, where_cl },
    );
}

/// Generate both `Serialize` and `Deserialize` forwarding impls for a transparent newtype.
pub fn genSerdeNewtypeBundle(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    inner_type: []const u8,
): ![]u8 {
    const ser = try genForwardSerialize(allocator, ty, field);
    defer { unsafe { allocator.free(ser); } }
    const fname: ([]const u8)? = switch (field) {
        .named => |n| n,
        .tuple_index => null,
    };
    const de = try genForwardDeserialize(allocator, ty, inner_type, fname);
    defer { unsafe { allocator.free(de); } }
    return try std.fmt.allocPrint(allocator, "{s}\n{s}", .{ ser, de });
}
