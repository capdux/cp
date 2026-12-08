const std = @import("std");
import * as fv from "../../packages/from-variant/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;
    const t0: [1][]const u8 = .{"Ident"};
    const t1: [1][]const u8 = .{"Lit"};
    const t2: [1][]const u8 = .{"SkipMe"};
    const variants: [3]fv.VariantSpec = .{
        fv.VariantSpec.init("Ident", &t0, true, false),
        fv.VariantSpec.init("Lit", &t1, true, false),
        fv.VariantSpec.init("Ignored", &t2, true, true),
    };
    const spec = fv.EnumSpec.init("Expr", "", &variants);
    const code = try fv.deriveFromVariant(allocator, spec);
    defer allocator.free(code);

    if (std.mem.indexOf(u8, code, "impl From<Ident> for Expr") == null) return error.MissingIdent;
    if (std.mem.indexOf(u8, code, "Expr::Lit(v)") == null) return error.MissingLit;
    if (std.mem.indexOf(u8, code, "SkipMe") != null) return error.IgnoredEmitted;
    if (!fv.isIgnoredAttr("#[from_variant(ignore)]")) return error.BadIgnoreAttr;
}
