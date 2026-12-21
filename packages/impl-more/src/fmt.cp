// impl_more::fmt — Code generators for forward_fmt! across all 9 core::fmt traits (src/fmt.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, TypeSpec, renderImplBlock } from "./generics.cp";

/// All 9 standard formatting traits in `core::fmt` supported by `impl_more::forward_fmt!`.
pub const FmtTrait = enum {
    Display,
    Debug,
    Binary,
    Octal,
    LowerHex,
    UpperHex,
    LowerExp,
    UpperExp,
    Pointer,

    pub fn traitPath(): []const u8 {
        return switch (_) {
            .Display => "::core::fmt::Display",
            .Debug => "::core::fmt::Debug",
            .Binary => "::core::fmt::Binary",
            .Octal => "::core::fmt::Octal",
            .LowerHex => "::core::fmt::LowerHex",
            .UpperHex => "::core::fmt::UpperHex",
            .LowerExp => "::core::fmt::LowerExp",
            .UpperExp => "::core::fmt::UpperExp",
            .Pointer => "::core::fmt::Pointer",
        };
    }

    pub fn shortName(): []const u8 {
        return switch (_) {
            .Display => "Display",
            .Debug => "Debug",
            .Binary => "Binary",
            .Octal => "Octal",
            .LowerHex => "LowerHex",
            .UpperHex => "UpperHex",
            .LowerExp => "LowerExp",
            .UpperExp => "UpperExp",
            .Pointer => "Pointer",
        };
    }

    pub static fn parse(name: []const u8): FmtTrait? {
        if (std.mem.eql(u8, name, "Display")) return .Display;
        if (std.mem.eql(u8, name, "Debug")) return .Debug;
        if (std.mem.eql(u8, name, "Binary")) return .Binary;
        if (std.mem.eql(u8, name, "Octal")) return .Octal;
        if (std.mem.eql(u8, name, "LowerHex")) return .LowerHex;
        if (std.mem.eql(u8, name, "UpperHex")) return .UpperHex;
        if (std.mem.eql(u8, name, "LowerExp")) return .LowerExp;
        if (std.mem.eql(u8, name, "UpperExp")) return .UpperExp;
        if (std.mem.eql(u8, name, "Pointer")) return .Pointer;
        return null;
    }
};

/// All 9 `FmtTrait` variants in canonical order.
pub const ALL_FMT_TRAITS: [9]FmtTrait = .{
    .Display,
    .Debug,
    .Binary,
    .Octal,
    .LowerHex,
    .UpperHex,
    .LowerExp,
    .UpperExp,
    .Pointer,
};

/// Numeric formatting traits (`Binary`, `Octal`, `LowerHex`, `UpperHex`).
pub const INTEGER_FMT_TRAITS: [4]FmtTrait = .{
    .Binary,
    .Octal,
    .LowerHex,
    .UpperHex,
};

/// Generate a single `impl core::fmt::<Trait> for Type` forwarding to `field`.
pub fn genForwardFmtTrait(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    fmt_trait: FmtTrait,
): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }
    const tpath = fmt_trait.traitPath();

    const body = try std.fmt.allocPrint(
        allocator,
        "    fn fmt(&self, f: &mut ::core::fmt::Formatter<'_>) -> ::core::fmt::Result {{\n        {s}::fmt(&{s}, f)\n    }}\n",
        .{ tpath, access },
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, tpath, body);
}

/// Generate forwarding impls for a slice of `FmtTrait`s (`forward_fmt!(Type => Display, Debug, LowerHex)`).
pub fn genForwardFmtList(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    field: FieldSelector,
    traits: []const FmtTrait,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < traits.len) : (i += 1) {
        if (i > 0) try out.appendByte('\n');
        const part = try genForwardFmtTrait(allocator, ty, field, traits[i]);
        defer { unsafe { allocator.free(part); } }
        try out.appendSlice(part);
    }
    return try out.toOwnedSlice();
}

/// Generate forwarding impls for all 4 integer radix traits (`Binary`, `Octal`, `LowerHex`, `UpperHex`).
pub fn genForwardIntegerFmt(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    return try genForwardFmtList(allocator, ty, field, &INTEGER_FMT_TRAITS);
}

/// Generate forwarding impls for all 9 `core::fmt` traits.
pub fn genForwardAllFmt(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    return try genForwardFmtList(allocator, ty, field, &ALL_FMT_TRAITS);
}
