// impl_more::error — Code generators for impl_error! (std::error::Error + source() delegation, src/error.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { FieldSelector, ImplMoreError, TypeSpec, renderImplBlock } from "./generics.cp";

/// Source delegation mode for an enum error variant.
pub const ErrorSourceKind = enum {
    /// Variant has no underlying error source (`None`).
    None,
    /// Tuple variant whose inner field is the source (`Some(err)`).
    TupleSource,
    /// Named struct variant with a designated `source` field (`Some(source)`).
    NamedSource,
    /// Transparent wrapper delegating `source()` to `inner.source()`.
    Transparent,
};

/// Single variant descriptor for `impl_error!` on an enum.
pub struct ErrorVariant {
    pub name: []const u8,
    pub source_kind: ErrorSourceKind,
    pub source_field: ([]const u8)? = null,

    pub static fn leaf(name: []const u8): ErrorVariant {
        return .{ .name = name, .source_kind = .None };
    }

    pub static fn wrapping(name: []const u8): ErrorVariant {
        return .{ .name = name, .source_kind = .TupleSource };
    }

    pub static fn namedSource(name: []const u8, field_name: []const u8): ErrorVariant {
        return .{ .name = name, .source_kind = .NamedSource, .source_field = field_name };
    }

    pub static fn transparent(name: []const u8): ErrorVariant {
        return .{ .name = name, .source_kind = .Transparent };
    }
}

/// Generate `impl std::error::Error for Struct` with optional `source()` field (`impl_error!`).
pub fn genErrorStruct(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    source_field: FieldSelector?,
    use_core_error: bool,
): ![]u8 {
    const trait_path: []const u8 = if (use_core_error) "::core::error::Error" else "::std::error::Error";
    if (sf := source_field) {
        const access = try sf.formatSelfAccess(allocator);
        defer { unsafe { allocator.free(access); } }
        const body = try std.fmt.allocPrint(
            allocator,
            "    fn source(&self) -> ::core::option::Option<&(dyn {s} + 'static)> {{\n        ::core::option::Option::Some(&{s})\n    }}\n",
            .{ trait_path, access },
        );
        defer { unsafe { allocator.free(body); } }
        return try renderImplBlock(allocator, ty, trait_path, body);
    }
    return try renderImplBlock(allocator, ty, trait_path, "");
}

/// Generate `impl std::error::Error for Enum` with full `source()` match arms (`impl_error!`).
pub fn genErrorEnum(
    allocator: std.mem.Allocator,
    enum_ty: TypeSpec,
    variants: []const ErrorVariant,
    use_core_error: bool,
): ![]u8 {
    if (variants.len == 0) return ImplMoreError.EmptyVariantList;
    const trait_path: []const u8 = if (use_core_error) "::core::error::Error" else "::std::error::Error";

    let has_any_source = false;
    for (v of variants) {
        if (v.source_kind != .None) {
            has_any_source = true;
            break;
        }
    }
    if (!has_any_source) {
        return try renderImplBlock(allocator, enum_ty, trait_path, "");
    }

    let body = OwnedBytes.init(allocator);

    const sig = try std.fmt.allocPrint(
        allocator,
        "    fn source(&self) -> ::core::option::Option<&(dyn {s} + 'static)> {{\n        match self {{\n",
        .{trait_path},
    );
    defer { unsafe { allocator.free(sig); } }
    try body.appendSlice(sig);

    for (v of variants) {
        switch (v.source_kind) {
            .None => {
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s} {{ .. }} => ::core::option::Option::None,\n",
                    .{v.name},
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .TupleSource => {
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s}(err) => ::core::option::Option::Some(err),\n",
                    .{v.name},
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .NamedSource => {
                const fname = v.source_field orelse "source";
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s} {{ {s}, .. }} => ::core::option::Option::Some({s}),\n",
                    .{ v.name, fname, fname },
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
            .Transparent => {
                const arm = try std.fmt.allocPrint(
                    allocator,
                    "            Self::{s}(inner) => {s}::source(inner),\n",
                    .{ v.name, trait_path },
                );
                defer { unsafe { allocator.free(arm); } }
                try body.appendSlice(arm);
            },
        }
    }

    try body.appendSlice("        }\n    }\n");
    return try renderImplBlock(allocator, enum_ty, trait_path, body.items);
}
