const std = @import("std");
import * as dn from "../../packages/derive-new/src/index.cp";

fn expectSnake(allocator: std.mem.Allocator, input: []const u8, expected: []const u8): !void {
    const actual = try dn.toSnakeCase(allocator, input);
    defer allocator.free(actual);
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("snake mismatch: {s} -> {s} (expected {s})\n", .{ input, actual, expected });
        return error.SnakeMismatch;
    }
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Upstream to_snake_case test suite
    try expectSnake(allocator, "", "");
    try expectSnake(allocator, "a", "a");
    try expectSnake(allocator, "B", "b");
    try expectSnake(allocator, "BC", "bc");
    try expectSnake(allocator, "Bc", "bc");
    try expectSnake(allocator, "bC", "b_c");
    try expectSnake(allocator, "Fred", "fred");
    try expectSnake(allocator, "CARGO", "cargo");
    try expectSnake(allocator, "_Hello", "_hello");
    try expectSnake(allocator, "QuxBaz", "qux_baz");
    try expectSnake(allocator, "FreeBSD", "free_bsd");
    try expectSnake(allocator, "specialK", "special_k");
    try expectSnake(allocator, "hello1World", "hello1_world");
    try expectSnake(allocator, "Keep_underscore", "keep_underscore");
    try expectSnake(allocator, "ThisISNotADrill", "this_is_not_a_drill");

    // 2. Struct with default, value, into, into_iter, PhantomData, visibility, lint forwarding
    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];
    const container_attrs: [2][]const u8 = .{
        "new(visibility = \"pub(crate)\")",
        "allow(clippy::too_many_arguments)",
    };
    const attr_val: [1][]const u8 = .{"new(value = \"42\")"};
    const attr_def: [1][]const u8 = .{"new(default)"};
    const attr_into: [1][]const u8 = .{"new(into)"};
    const attr_iter: [1][]const u8 = .{"new(into_iter = \"bool\")"};
    const fields: [6]dn.FieldDef = .{
        dn.FieldDef.named("x", "bool", empty_attrs),
        dn.FieldDef.named("y", "i32", &attr_val),
        dn.FieldDef.named("z", "Vec<String>", &attr_def),
        dn.FieldDef.named("name", "String", &attr_into),
        dn.FieldDef.named("flags", "Vec<bool>", &attr_iter),
        dn.FieldDef.named("marker", "std::marker::PhantomData<T>", empty_attrs),
    };
    const empty_variants_backing: [1]dn.VariantDef = .{.{
        .ident = "",
        .has_discriminant = false,
        .fields_kind = .Unit,
        .fields = fields[0..0],
    }};
    const out = try dn.deriveNew(allocator, .{
        .ident = "Foo",
        .impl_generics = "<T>",
        .ty_generics = "<T>",
        .where_clause = "",
        .attrs = &container_attrs,
        .data_kind = .Struct,
        .struct_fields_kind = .Named,
        .struct_fields = &fields,
        .variants = empty_variants_backing[0..0],
    });
    defer allocator.free(out);
    if (std.mem.indexOf(u8, out, "pub(crate) fn new(") == null) return error.MissingVis;
    if (std.mem.indexOf(u8, out, "#[allow(clippy::too_many_arguments)]") == null) return error.MissingLint;
    if (std.mem.indexOf(u8, out, "name: impl ::core::convert::Into<String>") == null) return error.MissingInto;
    if (std.mem.indexOf(u8, out, "flags: impl ::core::iter::IntoIterator<Item = bool>") == null) return error.MissingIntoIter;
    if (std.mem.indexOf(u8, out, "marker: ::core::marker::PhantomData") == null) return error.MissingPhantom;
    if (std.mem.indexOf(u8, out, "y: 42") == null) return error.MissingValue;

    // 3. Enum with 3 variants (unit, tuple, named)
    const v2_fields: [2]dn.FieldDef = .{
        dn.FieldDef.unnamed("bool", empty_attrs),
        dn.FieldDef.unnamed("u8", &attr_def),
    };
    const v3_fields: [1]dn.FieldDef = .{
        dn.FieldDef.named("x", "i32", empty_attrs),
    };
    const variants: [3]dn.VariantDef = .{
        .{ .ident = "FirstVariant", .has_discriminant = false, .fields_kind = .Unit, .fields = fields[0..0] },
        .{ .ident = "SecondVariant", .has_discriminant = false, .fields_kind = .Unnamed, .fields = &v2_fields },
        .{ .ident = "ThirdVariant", .has_discriminant = false, .fields_kind = .Named, .fields = &v3_fields },
    };
    const enum_out = try dn.deriveNew(allocator, .{
        .ident = "MyEnum",
        .impl_generics = "",
        .ty_generics = "",
        .where_clause = "",
        .attrs = empty_attrs,
        .data_kind = .Enum,
        .struct_fields_kind = .Unit,
        .struct_fields = fields[0..0],
        .variants = &variants,
    });
    defer allocator.free(enum_out);
    if (std.mem.indexOf(u8, enum_out, "pub fn new_first_variant()") == null) return error.MissingV1;
    if (std.mem.indexOf(u8, enum_out, "pub fn new_second_variant(f0: bool)") == null) return error.MissingV2;
    if (std.mem.indexOf(u8, enum_out, "pub fn new_third_variant(x: i32)") == null) return error.MissingV3;

    std.debug.print("testPkgDeriveNew: PASS\n", .{});
}
