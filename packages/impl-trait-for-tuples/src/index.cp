// Source: crates.io/impl-trait-for-tuples@0.2.3 (https://github.com/bkchr/impl-trait-for-tuples, Apache-2.0/MIT) | Upstream LOC: 1458 -> CP LOC: 1219 (83.6%)
// `#[impl_for_tuples(min?, max)]` attribute macro engine for full-automatic and semi-automatic tuple trait impls.

const std = @import("std");
export * from "./utils.cp";
export * from "./full_automatic.cp";
export * from "./semi_automatic.cp";
export * from "./parser.cp";

import { MinMax } from "./utils.cp";
import { TraitDef, fullAutomaticImpl } from "./full_automatic.cp";
import { SemiImplDef, semiAutomaticImpl } from "./semi_automatic.cp";

/// Expand `#[impl_for_tuples(args)]` in full-automatic mode on a `TraitDef`.
pub fn implForTuplesFull(allocator: std.mem.Allocator, args: []const u8, def: TraitDef): ![]u8 {
    const mm = try MinMax.parse(args);
    return fullAutomaticImpl(allocator, def, mm.min, mm.max);
}

/// Expand `#[impl_for_tuples(args)]` in semi-automatic mode on a `SemiImplDef`.
pub fn implForTuplesSemi(allocator: std.mem.Allocator, args: []const u8, def: SemiImplDef): ![]u8 {
    const mm = try MinMax.parse(args);
    return semiAutomaticImpl(allocator, def, mm.min, mm.max);
}
