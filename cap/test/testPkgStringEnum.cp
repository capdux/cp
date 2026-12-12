const std = @import("std");
import * as se from "../../packages/string-enum/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    const docs: [1][]const u8 = .{"/// `+`"};
    const extracted = try se.extractDocStrValue(&docs);
    if (!std.mem.eql(u8, extracted, "+")) return error.BadDocExtract;

    const plus_aliases: [1][]const u8 = .{"plus"};
    const variants: [2]se.StringVariant = .{
        se.StringVariant.withAliases("Add", "+", &plus_aliases),
        se.StringVariant.init("Minus", "-"),
    };
    const spec = se.StringEnumSpec.init("BinOp", &variants);
    if (!std.mem.eql(u8, spec.asStr(0).?, "+")) return error.BadAsStr;
    if (spec.fromStrIndex("plus").? != 0) return error.BadAliasLookup;
    if (spec.fromStrIndex("-").? != 1) return error.BadMinusLookup;
    if (se.totalMatchableStrings(spec) != 3) return error.BadTotal;

    const code = try se.deriveStringEnum(allocator, spec);
    defer allocator.free(code);
    if (std.mem.indexOf(u8, code, "BinOp::Add => \"+\",") == null) return error.BadGenAsStr;
    if (std.mem.indexOf(u8, code, "\"+\" | \"plus\" => Ok(BinOp::Add),") == null) return error.BadGenFromStr;
    if (std.mem.indexOf(u8, code, "impl ::std::fmt::Display for BinOp") == null) return error.BadGenDisplay;
}
