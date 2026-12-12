const std = @import("std");
import * as itft from "../../packages/impl-trait-for-tuples/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. MinMax parsing
    const m1 = try itft.MinMax.parse("5");
    if (m1.min != null or m1.max != 5) return error.WrongMinMax1;
    const m2 = try itft.MinMax.parse("2, 5");
    if (m2.min.? != 2 or m2.max != 5) return error.WrongMinMax2;
    try std.testing.expectError(itft.ImplTuplesError.InvalidMinMaxOrder, itft.MinMax.parse("5, 2"));
    try std.testing.expectError(itft.ImplTuplesError.MissingMacroArgs, itft.MinMax.parse(""));

    // 2. Full-automatic mode
    const args: [2]itft.FnArgDef = .{
        itft.FnArgDef.receiver("&self"),
        itft.FnArgDef.typed("_", "String"),
    };
    const items: [1]itft.TraitItemDef = .{
        itft.TraitItemDef.fnItem(.{
            .ident = "notify",
            .is_unsafe = false,
            .is_async = false,
            .generics = "",
            .args = &args,
            .return_type = "",
            .has_default_body = false,
        }),
    };
    const full_out = try itft.implForTuplesFull(allocator, "1, 2", .{
        .ident = "Notify",
        .visibility = "pub",
        .is_unsafe = false,
        .generics = "",
        .ty_generics = "",
        .where_clause = "",
        .items = &items,
    });
    defer allocator.free(full_out);
    if (std.mem.indexOf(u8, full_out, "impl<TupleElement0: Notify, TupleElement1: Notify> Notify for (TupleElement0, TupleElement1,) where String: Clone") == null) {
        return error.MissingFullImpl;
    }
    if (std.mem.indexOf(u8, full_out, "self.1.notify(tuple_element_unique_ident_0.clone());") == null) {
        return error.MissingDelegation;
    }

    // 3. Semi-automatic mode (type, const, where, method with Tuple.notify()? & arg.Tuple)
    const empty_attrs_backing: [1][]const u8 = .{""};
    const semi_items: [5]itft.SemiImplItem = .{
        itft.SemiImplItem.forTuples("type Ret = ( #( Tuple::Ret ),* );"),
        itft.SemiImplItem.forTuples("const VALUE: u32 = #( Tuple::VALUE )+*;"),
        itft.SemiImplItem.forTuples("where #( Tuple: Trait<FixedType=u32> )*"),
        itft.SemiImplItem.method("fn test(arg: Self::Arg) -> Self::Ret", "for_tuples!( ( #( Tuple::test(arg.Tuple) ),* ) )", false),
        itft.SemiImplItem.method("fn test_with_self(&self) -> Result<(), ()>", "for_tuples!( #( Tuple.test_with_self()?; )* ); Ok(())", true),
    };
    const semi_out = try itft.implForTuplesSemi(allocator, "1, 2", .{
        .is_unsafe = false,
        .generics = "",
        .trait_path = "Trait",
        .self_ty = "Tuple",
        .where_clause = "",
        .attrs = empty_attrs_backing[0..0],
        .items = &semi_items,
    });
    defer allocator.free(semi_out);
    if (std.mem.indexOf(u8, semi_out, "type Ret = (TupleElement0::Ret, TupleElement1::Ret, );") == null) {
        return error.MissingSemiType;
    }
    if (std.mem.indexOf(u8, semi_out, "const VALUE: u32 = TupleElement0::VALUE + TupleElement1::VALUE;") == null) {
        return error.MissingSemiConst;
    }
    if (std.mem.indexOf(u8, semi_out, "where TupleElement0: Trait<FixedType=u32>, TupleElement1: Trait<FixedType=u32>") == null) {
        return error.MissingSemiWhere;
    }
    if (std.mem.indexOf(u8, semi_out, "self.1.test_with_self()?;") == null) {
        return error.MissingSemiSelfCall;
    }
    if (std.mem.indexOf(u8, semi_out, "TupleElement1::test(arg.1)") == null) {
        return error.MissingSemiArgTuple;
    }

    // 4. Custom trait bound attribute
    const custom_attrs: [1][]const u8 = .{"tuple_types_custom_trait_bound(Send + Sync)"};
    const custom_out = try itft.implForTuplesSemi(allocator, "1", .{
        .is_unsafe = false,
        .generics = "",
        .trait_path = "Marker",
        .self_ty = "&Tuple",
        .where_clause = "",
        .attrs = &custom_attrs,
        .items = semi_items[0..0],
    });
    defer allocator.free(custom_out);
    if (std.mem.indexOf(u8, custom_out, "impl<TupleElement0: Send + Sync> Marker for (&TupleElement0,)") == null) {
        return error.MissingCustomBound;
    }

    std.debug.print("testPkgImplTraitForTuples: PASS\n", .{});
}
