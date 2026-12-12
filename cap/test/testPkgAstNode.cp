const std = @import("std");
import * as an from "../../packages/ast-node/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];

    // 1. Spanned derive (struct with `span` field + lo/hi)
    const s_fields: [2]an.FieldDef = .{
        an.FieldDef.named("span", "Span", empty_attrs),
        an.FieldDef.named("sym", "Atom", empty_attrs),
    };
    const empty_vars_backing: [1]an.VariantDef = .{.{
        .ident = "",
        .attrs = empty_attrs,
        .fields_kind = .Unit,
        .fields = s_fields[0..0],
        .discriminant = null,
    }};
    const struct_in = an.DeriveInput{
        .ident = "Ident",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .attrs = empty_attrs,
        .data_kind = .Struct,
        .struct_fields_kind = .Named,
        .struct_fields = &s_fields,
        .variants = empty_vars_backing[0..0],
    };
    const sp_out = try an.deriveSpanned(allocator, struct_in);
    defer allocator.free(sp_out);
    if (std.mem.indexOf(u8, sp_out, "impl swc_common::Spanned for Ident") == null) return error.MissingSpanned;
    if (std.mem.indexOf(u8, sp_out, "swc_common::Spanned::span(_span)") == null) return error.MissingSpanCall;

    // 2. DeserializeEnum with multiple tags and wildcard
    const tag_lit: [2][]const u8 = .{ "tag(\"StringLiteral\")", "tag(\"NumericLiteral\")" };
    const tag_wild: [1][]const u8 = .{"tag(\"*\")"};
    const lit_f: [1]an.FieldDef = .{an.FieldDef.unnamed("Lit", empty_attrs)};
    const other_f: [1]an.FieldDef = .{an.FieldDef.unnamed("Other", empty_attrs)};
    const enum_vars: [2]an.VariantDef = .{
        .{ .ident = "Lit", .attrs = &tag_lit, .fields_kind = .Unnamed, .fields = &lit_f, .discriminant = null },
        .{ .ident = "Other", .attrs = &tag_wild, .fields_kind = .Unnamed, .fields = &other_f, .discriminant = null },
    };
    const enum_in = an.DeriveInput{
        .ident = "Expr",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .attrs = empty_attrs,
        .data_kind = .Enum,
        .struct_fields_kind = .Unit,
        .struct_fields = s_fields[0..0],
        .variants = &enum_vars,
    };
    const de_out = try an.deriveDeserializeEnum(allocator, enum_in);
    defer allocator.free(de_out);
    if (std.mem.indexOf(u8, de_out, "\"StringLiteral\" | \"NumericLiteral\" => Ok(__TypeVariant::Lit)") == null) {
        return error.MissingMultiTag;
    }
    if (std.mem.indexOf(u8, de_out, "_ => Ok(__TypeVariant::Other)") == null) {
        return error.MissingWildcardTag;
    }

    // 3. CBOR Encode & Decode for Struct and Enum
    const enc_s = try an.deriveEncode(allocator, struct_in);
    defer allocator.free(enc_s);
    if (std.mem.indexOf(u8, enc_s, "Array<()>>::bounded(2, writer)?") == null) return error.MissingEncodeBounded;

    const dec_s = try an.deriveDecode(allocator, struct_in);
    defer allocator.free(dec_s);
    if (std.mem.indexOf(u8, dec_s, "for _ in 0..(len - 2)") == null) return error.MissingDecodeSkip;

    const enc_e = try an.deriveEncode(allocator, enum_in);
    defer allocator.free(enc_e);
    if (std.mem.indexOf(u8, enc_e, "Expr::Lit(value)") == null) return error.MissingEnumEncode;

    const dec_e = try an.deriveDecode(allocator, enum_in);
    defer allocator.free(dec_e);
    if (std.mem.indexOf(u8, dec_e, "1 => Expr::Lit(") == null) return error.MissingEnumDecode;

    // 4. #[ast_node("Identifier", no_partial_eq)] & #[ast_serde]
    const node_out = try an.expandAstNode(allocator, "\"Identifier\", no_partial_eq", struct_in, "pub struct Ident {}");
    defer allocator.free(node_out);
    if (std.mem.indexOf(u8, node_out, "const TYPE: &'static str = \"Identifier\";") == null) return error.MissingAstNodeType;
    if (std.mem.indexOf(u8, node_out, "PartialEq") != null) return error.UnexpectedPartialEq;

    const serde_enum = try an.expandAstSerde(allocator, "", enum_in, "pub enum Expr {}");
    defer allocator.free(serde_enum);
    if (std.mem.indexOf(u8, serde_enum, "#[serde(untagged)]") == null) return error.MissingUntagged;

    try std.testing.expectError(an.AstNodeError.AstSerdeEnumAcceptsNoArgs, an.expandAstSerde(allocator, "\"Bad\"", enum_in, "pub enum Expr {}"));

    std.debug.print("testPkgAstNode: PASS\n", .{});
}
