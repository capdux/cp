const std = @import("std");
import * as enumn from "../../packages/enumn/src/index.cp";

enum Letter: u8 {
    A = 65,
    B = 66,
    C = 67,
}

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Runtime comptime-generic enum lookup
    const a = enumn.fromInt(Letter, @as(u8, 65));
    if (a == null or a.? != Letter.A) return error.BadLetterA;
    if (enumn.fromInt(Letter, @as(u8, 99)) != null) return error.ExpectedNull;
    if (!enumn.isValidDiscriminant(Letter, 66)) return error.BadValidDisc;

    // 2. Codegen deriveN with explicit #[repr(u8)]
    const variants: [2]enumn.VariantDecl = .{
        enumn.VariantDecl.withValue("A", 65),
        enumn.VariantDecl.withValue("B", 66),
    };
    const decl = enumn.EnumDecl.init("Letter", "u8", &variants);
    const code = try enumn.deriveN(allocator, decl);
    defer allocator.free(code);
    if (std.mem.indexOf(u8, code, "pub fn n(value: u8) -> Option<Self>") == null) return error.BadSig;
    if (std.mem.indexOf(u8, code, "discriminant::A => Some(Letter::A),") == null) return error.BadArm;

    // 3. Discriminant resolver
    if (nm := enumn.resolveDiscriminant(decl, 66)) {
        if (!std.mem.eql(u8, nm, "B")) return error.BadResolved;
    } else return error.MissingResolved;
}
