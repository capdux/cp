// impl_more::display — Code generators for impl_display_enum! and forward_display! (src/display.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Formatting pattern for an enum variant in `impl_display_enum!`.
pub const DisplayVariantKind = enum {
    /// Unit variant: `Variant => "message"`
    Unit,
    /// Tuple variant: `Variant(a, b) => "fmt {} {}"`
    Tuple,
    /// Struct variant: `Variant { x, y } => "fmt {x} {y}"`
    Struct,
    /// Transparent delegation: `Variant(inner) => "{inner}"`
    Transparent,
};

/// Single enum variant arm in `impl_display_enum!`.
pub struct DisplayVariant {
    pub name: []const u8,
    pub kind: DisplayVariantKind,
    pub bindings: []const []const u8 = &.{},
    pub fmt_str: []const u8,

    pub static fn unit(name: []const u8, msg: []const u8): DisplayVariant {
        return .{ .name = name, .kind = .Unit, .fmt_str = msg };
    }

    pub static fn tuple(name: []const u8, bindings: []const []const u8, fmt_str: []const u8): DisplayVariant {
        return .{ .name = name, .kind = .Tuple, .bindings = bindings, .fmt_str = fmt_str };
    }

    pub static fn structVar(name: []const u8, bindings: []const []const u8, fmt_str: []const u8): DisplayVariant {
        return .{ .name = name, .kind = .Struct, .bindings = bindings, .fmt_str = fmt_str };
    }

    pub static fn transparent(name: []const u8): DisplayVariant {
        return .{ .name = name, .kind = .Transparent, .fmt_str = "{}" };
    }
}

/// Generate `impl core::fmt::Display for Enum` covering all variants (`impl_display_enum!`).
pub fn genDisplayEnum(allocator: std.mem.Allocator, enum_ty: TypeSpec, variants: []const DisplayVariant): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    let body = OwnedBytes.init(allocator);

    try body.appendSlice("    fn fmt(&self, f: &mut ::core::fmt::Formatter<'_>) -> ::core::fmt::Result {\n");
    try body.appendSlice("        match self {\n");

    for (v of variants) {
        if (v.name.len == 0) return ImplMoreError.EmptyTypeName;
        switch (v.kind) {
            .Unit => {
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s} => f.write_str(\"{s}\"),\n",
                    .{ v.name, v.fmt_str },
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .Transparent => {
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s}(inner) => ::core::fmt::Display::fmt(inner, f),\n",
                    .{v.name},
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .Tuple => {
                let pat: std.ArrayList(u8) = .empty;
                defer pat.deinit(allocator);
                let i: usize = 0;
                while (i < v.bindings.len) : (i += 1) {
                    if (i > 0) try pat.appendSlice(allocator, ", ");
                    try pat.appendSlice(allocator, v.bindings[i]);
                }
                const arm = if (v.bindings.len > 0)
                    try std.fmt.allocPrint(
                        allocator,
                        "            Self::{s}({s}) => ::core::write!(f, \"{s}\", {s}),\n",
                        .{ v.name, pat.items, v.fmt_str, pat.items },
                    )
                else
                    try std.fmt.allocPrint(
                        allocator,
                        "            Self::{s}() => f.write_str(\"{s}\"),\n",
                        .{ v.name, v.fmt_str },
                    );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .Struct => {
                let pat: std.ArrayList(u8) = .empty;
                defer pat.deinit(allocator);
                let i: usize = 0;
                while (i < v.bindings.len) : (i += 1) {
                    if (i > 0) try pat.appendSlice(allocator, ", ");
                    try pat.appendSlice(allocator, v.bindings[i]);
                }
                const arm = if (v.bindings.len > 0)
                    try std.fmt.allocPrint(
                        allocator,
                        "            Self::{s} {{ {s} }} => ::core::write!(f, \"{s}\", {s}),\n",
                        .{ v.name, pat.items, v.fmt_str, pat.items },
                    )
                else
                    try std.fmt.allocPrint(
                        allocator,
                        "            Self::{s} {{}} => f.write_str(\"{s}\"),\n",
                        .{ v.name, v.fmt_str },
                    );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
        }
    }

    try body.appendSlice("        }\n    }\n");
    return try renderImplBlock(allocator, enum_ty, "::core::fmt::Display", body.items);
}

/// Generate `impl core::fmt::Display` forwarding directly to an inner field (`forward_display!`).
pub fn genForwardDisplay(allocator: std.mem.Allocator, ty: TypeSpec, field: FieldSelector): ![]u8 {
    const access = try field.formatSelfAccess(allocator);
    defer { unsafe { allocator.free(access); } }
    const body = try std.fmt.allocPrint(
        allocator,
        "    fn fmt(&self, f: &mut ::core::fmt::Formatter<'_>) -> ::core::fmt::Result {{\n        ::core::fmt::Display::fmt(&{s}, f)\n    }}\n",
        .{access},
    );
    defer { unsafe { allocator.free(body); } }
    return try renderImplBlock(allocator, ty, "::core::fmt::Display", body);
}
