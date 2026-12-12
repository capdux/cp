// Source: crates.io/ast_node@8.0.0 (https://github.com/swc-project/swc.git, Apache-2.0) | Upstream LOC: 1712 -> CP LOC: 1398 (81.7%)
// SWC AST node attribute & derive macro expanders: `#[ast_node]`, `#[ast_serde]`, `Spanned`, `DeserializeEnum`, `Encode`, `Decode`.

const std = @import("std");
export * from "./types.cp";
export * from "./spanned.cp";
export * from "./enum_deserialize.cp";
export * from "./encoding_encode.cp";
export * from "./encoding_decode.cp";
export * from "./ast_node_macro.cp";

import { AstNodeError, DeriveInput } from "./types.cp";

/// Parsed arguments for `#[ast_node("TypeName")]` or `#[ast_node("TypeName", no_partial_eq)]`.
pub struct AstNodeArgs {
    pub ty: []const u8,
    pub no_partial_eq: bool,

    pub static fn parse(raw: []const u8): !AstNodeArgs {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len < 2 or t[0] != '"') return AstNodeError.UnexpectedAstNodeArgs;
        const end_q = std.mem.indexOfScalarPos(u8, t, 1, '"') orelse return AstNodeError.UnexpectedAstNodeArgs;
        const ty_name = t[1..end_q];
        const rest = std.mem.trim(u8, t[end_q + 1 ..], " \t\r\n");
        if (rest.len == 0) {
            return .{ .ty = ty_name, .no_partial_eq = false };
        }
        if (rest[0] != ',') return AstNodeError.UnexpectedAstNodeArgs;
        const opt = std.mem.trim(u8, rest[1..], " \t\r\n");
        if (std.mem.eql(u8, opt, "no_partial_eq")) {
            return .{ .ty = ty_name, .no_partial_eq = true };
        }
        return AstNodeError.UnknownAstNodeOption;
    }
}

/// Parsed options for `#[ast_node(no_clone, no_unknown)]` on enums.
pub struct EnumAstNodeOptions {
    pub no_clone: bool,
    pub no_unknown: bool,

    pub static fn parse(raw: []const u8): !EnumAstNodeOptions {
        let no_clone = false;
        let no_unknown = false;
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len == 0) return .{ .no_clone = false, .no_unknown = false };

        let start: usize = 0;
        let i: usize = 0;
        while (i <= t.len) {
            if (i == t.len or t[i] == ',') {
                const tok = std.mem.trim(u8, t[start..i], " \t\r\n");
                if (tok.len > 0) {
                    if (std.mem.eql(u8, tok, "no_clone")) {
                        no_clone = true;
                    } else if (std.mem.eql(u8, tok, "no_unknown")) {
                        no_unknown = true;
                    } else {
                        return AstNodeError.UnknownAstNodeOption;
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return .{ .no_clone = no_clone, .no_unknown = no_unknown };
    }
}

/// Emit `impl ::swc_common::AstNode for <Ident> { const TYPE: &'static str = "..."; }`.
pub fn expandAstNodeStructImpl(allocator: std.mem.Allocator, args: AstNodeArgs, input: DeriveInput): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "impl{s} ::swc_common::AstNode for {s}{s}{s} {{\n    const TYPE: &'static str = \"{s}\";\n}}",
        .{ input.impl_generics, input.ident, input.ty_generics, input.where_clause, args.ty },
    );
}

/// Expand `#[ast_serde(...)]` attribute macro on a struct or enum.
pub fn expandAstSerde(allocator: std.mem.Allocator, raw_args: []const u8, input: DeriveInput, item_source: []const u8): ![]u8 {
    const trimmed_args = std.mem.trim(u8, raw_args, " \t\r\n");
    if (input.data_kind == .Enum) {
        if (trimmed_args.len > 0) return AstNodeError.AstSerdeEnumAcceptsNoArgs;
        return std.fmt.allocPrint(
            allocator,
            "#[derive(::serde::Serialize, ::swc_common::DeserializeEnum)]\n#[serde(untagged)]\n{s}",
            .{item_source},
        );
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "#[derive(::serde::Serialize, ::serde::Deserialize)]\n");
    if (trimmed_args.len > 0) {
        const parsed = try AstNodeArgs.parse(trimmed_args);
        if (input.data_kind == .Struct and input.struct_fields_kind == .Named) {
            try out.appendSlice(allocator, "#[serde(tag = \"type\")]\n");
        }
        try out.appendSlice(allocator, "#[serde(rename_all = \"camelCase\")]\n");
        const ren = try std.fmt.allocPrint(allocator, "#[serde(rename = \"{s}\")]\n", .{parsed.ty});
        defer allocator.free(ren);
        try out.appendSlice(allocator, ren);
    } else {
        try out.appendSlice(allocator, "#[serde(rename_all = \"camelCase\")]\n");
    }
    try out.appendSlice(allocator, item_source);
    return out.toOwnedSlice(allocator);
}

/// Expand `#[ast_node(...)]` attribute macro on a struct or enum.
pub fn expandAstNode(allocator: std.mem.Allocator, raw_args: []const u8, input: DeriveInput, item_source: []const u8): ![]u8 {
    const trimmed_args = std.mem.trim(u8, raw_args, " \t\r\n");
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (input.data_kind == .Enum) {
        const opts = try EnumAstNodeOptions.parse(trimmed_args);
        try out.appendSlice(allocator, "#[allow(clippy::derive_partial_eq_without_eq)]\n");
        try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", derive(::serde::Serialize))]\n");
        try out.appendSlice(allocator, "#[derive(::swc_common::FromVariant, ::swc_common::Spanned, Debug, PartialEq, ::swc_common::DeserializeEnum)]\n");
        if (!opts.no_clone) try out.appendSlice(allocator, "#[derive(Clone)]\n");
        if (!opts.no_unknown) {
            try out.appendSlice(allocator, "#[cfg_attr(swc_ast_unknown, non_exhaustive)]\n");
            let all_unit = true;
            let vi: usize = 0;
            while (vi < input.variants.len) {
                if (input.variants[vi].fields.len > 0) {
                    all_unit = false;
                    break;
                }
                vi += 1;
            }
            if (all_unit) {
                try out.appendSlice(allocator, "// injected variant: Unknown(u32)\n");
            } else {
                try out.appendSlice(allocator, "// injected variant: Unknown(u32, swc_common::unknown::Unknown)\n");
            }
        }
        try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", serde(untagged))]\n");
        try out.appendSlice(allocator, "#[cfg_attr(feature = \"encoding-impl\", derive(::swc_common::Encode, ::swc_common::Decode))]\n");
        try out.appendSlice(allocator, item_source);
        return out.toOwnedSlice(allocator);
    }

    let parsed_opt: AstNodeArgs? = null;
    if (trimmed_args.len > 0) {
        parsed_opt = try AstNodeArgs.parse(trimmed_args);
    }

    const partial_eq = if (p := parsed_opt) (if (p.no_partial_eq) "" else ", PartialEq") else ", PartialEq";
    try out.appendSlice(allocator, "#[allow(clippy::derive_partial_eq_without_eq)]\n");
    const drv = try std.fmt.allocPrint(allocator, "#[derive(::swc_common::Spanned, Clone, Debug{s})]\n", .{partial_eq});
    defer allocator.free(drv);
    try out.appendSlice(allocator, drv);
    try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", derive(::serde::Serialize, ::serde::Deserialize))]\n");
    if (p := parsed_opt) {
        if (input.data_kind == .Struct and input.struct_fields_kind == .Named) {
            try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", serde(tag = \"type\"))]\n");
        }
        try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", serde(rename_all = \"camelCase\"))]\n");
        const ren = try std.fmt.allocPrint(allocator, "#[cfg_attr(feature = \"serde-impl\", serde(rename = \"{s}\"))]\n", .{p.ty});
        defer allocator.free(ren);
        try out.appendSlice(allocator, ren);
    } else {
        try out.appendSlice(allocator, "#[cfg_attr(feature = \"serde-impl\", serde(rename_all = \"camelCase\"))]\n");
    }
    try out.appendSlice(allocator, "#[cfg_attr(feature = \"encoding-impl\", derive(::swc_common::Encode, ::swc_common::Decode))]\n");
    try out.appendSlice(allocator, item_source);
    if (p := parsed_opt) {
        const impl_blk = try expandAstNodeStructImpl(allocator, p, input);
        defer allocator.free(impl_blk);
        try out.append(allocator, '\n');
        try out.appendSlice(allocator, impl_blk);
    }
    return out.toOwnedSlice(allocator);
}
