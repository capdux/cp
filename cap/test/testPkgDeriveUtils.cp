const std = @import("std");
import * as du from "../../packages/derive-utils/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const pairs: [2]du.EnumVariantSingle = .{
        .{ .ident = "A", .field_type = "A" },
        .{ .ident = "B", .field_type = "B" },
    };
    let data = try du.EnumData.fromPairs(allocator, "Enum", "<A, B>", "<A, B>", "", &pairs);
    defer data.deinit(allocator);

    const empty_attrs_backing: [1][]const u8 = .{""};
    const empty_attrs: []const []const u8 = empty_attrs_backing[0..0];
    const next_args: [1]du.TraitFnArg = .{du.TraitFnArg.receiver("&mut self")};
    const size_args: [1]du.TraitFnArg = .{du.TraitFnArg.receiver("&self")};
    const items: [3]du.TraitItemDef = .{
        du.TraitItemDef.assocType("Item"),
        du.TraitItemDef.fnItem(.{
            .attrs = empty_attrs,
            .is_unsafe = false,
            .ident = "next",
            .generics = "",
            .args = &next_args,
            .return_type = "Option<Self::Item>",
            .where_clause = "",
            .has_default_body = false,
        }),
        du.TraitItemDef.fnItem(.{
            .attrs = empty_attrs,
            .is_unsafe = false,
            .ident = "size_hint",
            .generics = "",
            .args = &size_args,
            .return_type = "(usize, Option<usize>)",
            .where_clause = "",
            .has_default_body = false,
        }),
    };
    const out = try du.deriveTrait(allocator, data, "std::iter::Iterator", empty_attrs, .{
        .is_unsafe = false,
        .ident = "Iterator",
        .generics = "",
        .ty_generics = "",
        .supertrait = null,
        .where_clause = "",
        .items = &items,
    });
    defer allocator.free(out);

    if (std.mem.indexOf(u8, out, "impl<A, B> std::iter::Iterator for Enum<A, B>") == null) return error.MissingImpl;
    if (std.mem.indexOf(u8, out, "B: std::iter::Iterator<Item = <A as std::iter::Iterator>::Item>") == null) return error.MissingWhere;
    if (std.mem.indexOf(u8, out, "type Item = <A as std::iter::Iterator>::Item;") == null) return error.MissingAssocType;
    if (std.mem.indexOf(u8, out, "Enum::B(x) => <B as std::iter::Iterator>::next(x),") == null) return error.MissingArm;

    // Validation errors: empty enum rejected
    const empty_vars_backing: [1]du.EnumVariantDef = .{.{ .ident = "X", .fields_kind = .Unit, .field_types = empty_attrs, .has_discriminant = false }};
    try std.testing.expectError(du.DeriveUtilsError.EmptyEnum, du.EnumData.parse(allocator, .{
        .ident = "E",
        .generics = "",
        .ty_generics = "",
        .where_clause = "",
        .variants = empty_vars_backing[0..0],
    }));

    std.debug.print("testPkgDeriveUtils: PASS\n", .{});
}
