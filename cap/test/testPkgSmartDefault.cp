const std = @import("std");
import * as sd from "../../packages/smart-default/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Parse attribute variants
    const a1 = (try sd.parseAttribute("default")).?;
    if (a1.code != null) return error.ExpectedMarker;
    const a2 = (try sd.parseAttribute("default = 12")).?;
    if (!std.mem.eql(u8, a2.code.?, "12")) return error.WrongNameValue;
    if (a2.conversionStrategy() != .NoConversion) return error.WrongStrategyInt;
    const a3 = (try sd.parseAttribute("default = \"four\"")).?;
    if (a3.conversionStrategy() != .Into) return error.WrongStrategyStr;
    const a4 = (try sd.parseAttribute("default(_code = \"vec![1, 2, 3]\")")).?;
    if (!std.mem.eql(u8, a4.code.?, "vec![1, 2, 3]")) return error.WrongCodeHack;
    if (a4.conversionStrategy() != .NoConversion) return error.WrongStrategyCodeHack;

    // 2. Enum with #[default] variant + named fields
    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];
    const v_default_attrs: [1][]const u8 = .{"default"};
    const f_a_attrs: [1][]const u8 = .{"default = 12"};
    const f_c_attrs: [1][]const u8 = .{"default(Some(Default::default()))"};
    const f_d_attrs: [1][]const u8 = .{"default(_code = \"vec![1, 2, 3]\")"};
    const f_e_attrs: [1][]const u8 = .{"default = \"four\""};
    const baz_fields: [5]sd.FieldDef = .{
        sd.FieldDef.named("a", &f_a_attrs),
        sd.FieldDef.named("b", empty_attrs),
        sd.FieldDef.named("c", &f_c_attrs),
        sd.FieldDef.named("d", &f_d_attrs),
        sd.FieldDef.named("e", &f_e_attrs),
    };
    const empty_fields_backing: [1]sd.FieldDef = .{sd.FieldDef.unnamed(empty_attrs)};
    const empty_fields: []const sd.FieldDef = empty_fields_backing[0..0];
    const variants: [2]sd.VariantDef = .{
        .{ .ident = "Bar", .attrs = empty_attrs, .fields_kind = .Unit, .fields = empty_fields },
        .{ .ident = "Baz", .attrs = &v_default_attrs, .fields_kind = .Named, .fields = &baz_fields },
    };
    const out = try sd.deriveSmartDefault(allocator, .{
        .ident = "Foo",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .data_kind = .Enum,
        .struct_fields_kind = .Unit,
        .struct_fields = empty_fields,
        .variants = &variants,
    });
    defer allocator.free(out);
    if (std.mem.indexOf(u8, out, "impl Default for Foo") == null) return error.MissingImpl;
    if (std.mem.indexOf(u8, out, "Foo::Baz") == null) return error.MissingVariant;
    if (std.mem.indexOf(u8, out, "e: (\"four\").into()") == null) return error.MissingInto;
    if (std.mem.indexOf(u8, out, "d: vec![1, 2, 3]") == null) return error.MissingCode;

    // 3. Error cases: union rejected
    const union_res = sd.deriveSmartDefault(allocator, .{
        .ident = "U",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .data_kind = .Union,
        .struct_fields_kind = .Unit,
        .struct_fields = empty_fields,
        .variants = variants[0..0],
    });
    try std.testing.expectError(sd.SmartDefaultError.UnionNotSupported, union_res);

    std.debug.print("testPkgSmartDefault: PASS\n", .{});
}
