// Extended `#[ast_node]` struct & enum validation, tag collection, and serde helper codegen.

const std = @import("std");
import {
    AstNodeError,
    DeriveInput,
    FieldDef,
    FieldsKind,
    isAttrName,
    isEncodingUnknown,
} from "./types.cp";
import { extractVariantTags } from "./enum_deserialize.cp";

/// Filter field attributes to only `#[serde(...)]` and `#[cfg(...)]` attributes
/// (mirrors the serde helper item filter in `ast_node_macro.rs`).
pub fn collectSerdeAndCfgAttrs(allocator: std.mem.Allocator, attrs: []const []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < attrs.len) {
        if (isAttrName(attrs[i], "serde") or isAttrName(attrs[i], "cfg")) {
            try out.append(allocator, attrs[i]);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Generate a custom `serde::Deserialize` impl checking `node.ty == <Self as AstNode>::TYPE`
/// for a named AST node struct.
pub fn expandTaggedStructDeserializer(
    allocator: std.mem.Allocator,
    input: DeriveInput,
): ![]u8 {
    if (input.data_kind != .Struct or input.struct_fields_kind != .Named) {
        return AstNodeError.UnexpectedAstNodeArgs;
    }

    let item_fields: std.ArrayListUnmanaged(u8) = .empty;
    defer item_fields.deinit(allocator);
    let assign_fields: std.ArrayListUnmanaged(u8) = .empty;
    defer assign_fields.deinit(allocator);

    let i: usize = 0;
    while (i < input.struct_fields.len) {
        const f = input.struct_fields[i];
        const fname = f.ident orelse return AstNodeError.UnexpectedAstNodeArgs;
        const kept = try collectSerdeAndCfgAttrs(allocator, f.attrs);
        defer allocator.free(kept);

        let k: usize = 0;
        while (k < kept.len) {
            try item_fields.appendSlice(allocator, "            #[");
            try item_fields.appendSlice(allocator, kept[k]);
            try item_fields.appendSlice(allocator, "]\n");
            k += 1;
        }
        const fdecl = try std.fmt.allocPrint(allocator, "            {s}: {s},\n", .{ fname, f.ty });
        defer allocator.free(fdecl);
        try item_fields.appendSlice(allocator, fdecl);

        const fassign = try std.fmt.allocPrint(allocator, "            {s}: node.node.{s},\n", .{ fname, fname });
        defer allocator.free(fassign);
        try assign_fields.appendSlice(allocator, fassign);
        i += 1;
    }

    return std.fmt.allocPrint(
        allocator,
        "impl<'de> ::serde::Deserialize<'de> for {s}{s}{s} {{\n    fn deserialize<D>(deserializer: D) -> Result<Self, D::Error>\n    where\n        D: ::serde::Deserializer<'de>,\n    {{\n        use ::serde::de::Error;\n        #[derive(::serde::Deserialize)]\n        #[serde(rename_all = \"camelCase\")]\n        struct Item {{\n{s}        }}\n        let node = ::swc_common::serializer::Node::<Item>::deserialize(deserializer)?;\n        if node.ty != <Self as ::swc_common::AstNode>::TYPE {{\n            return Err(D::Error::unknown_variant(&node.ty, &[<Self as ::swc_common::AstNode>::TYPE]));\n        }}\n        Ok({s} {{\n{s}        }})\n    }}\n}}",
        .{
            input.ident,
            input.ty_generics,
            input.where_clause,
            item_fields.items,
            input.ident,
            assign_fields.items,
        },
    );
}

/// Collect all explicit `#[tag("...")]` strings across all non-unknown variants of an enum.
pub fn collectAllEnumTags(allocator: std.mem.Allocator, input: DeriveInput): ![][]const u8 {
    if (input.data_kind != .Enum) return AstNodeError.NonEnumForDeserializeEnum;
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.variants.len) {
        const v = input.variants[i];
        if (isEncodingUnknown(v.attrs)) {
            i += 1;
            continue;
        }
        const tags = try extractVariantTags(allocator, v.attrs);
        defer allocator.free(tags);
        let t: usize = 0;
        while (t < tags.len) {
            if (!std.mem.eql(u8, tags[t], "*")) {
                try out.append(allocator, tags[t]);
            }
            t += 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Count how many fields in a struct participate in CBOR encoding (excluding `#[encoding(ignore)]`).
pub fn countEncodedStructFields(fields: []const FieldDef): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < fields.len) {
        let ignored = false;
        let a: usize = 0;
        while (a < fields[i].attrs.len) {
            if (isAttrName(fields[i].attrs[a], "encoding") and std.mem.indexOf(u8, fields[i].attrs[a], "ignore") != null) {
                ignored = true;
                break;
            }
            a += 1;
        }
        if (!ignored) n += 1;
        i += 1;
    }
    return n;
}

/// Check whether an enum has at least one `#[tag("*")]` wildcard variant.
pub fn enumHasWildcardTag(allocator: std.mem.Allocator, input: DeriveInput): !bool {
    if (input.data_kind != .Enum) return AstNodeError.NonEnumForDeserializeEnum;
    let i: usize = 0;
    while (i < input.variants.len) {
        const v = input.variants[i];
        if (isEncodingUnknown(v.attrs)) {
            i += 1;
            continue;
        }
        const tags = try extractVariantTags(allocator, v.attrs);
        defer allocator.free(tags);
        if (tags.len == 1 and std.mem.eql(u8, tags[0], "*")) return true;
        i += 1;
    }
    return false;
}
