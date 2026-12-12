// Source: crates.io/derive_utils@0.16.0 (https://github.com/taiki-e/derive_utils, Apache-2.0 OR MIT) | Upstream LOC: 811 -> CP LOC: 665 (82.0%)
// Procedural macro helper for deriving traits on enums by delegating to single-field variants.

const std = @import("std");
export * from "./ast.cp";
export * from "./parse.cp";

import { EnumData, EnumInput } from "./ast.cp";
import { EnumImpl, TraitDef, TraitMethodDef, deriveTrait } from "./parse.cp";

/// Convenience wrapper matching `quick_derive!`: validate `EnumInput` and derive `trait_def`.
pub fn quickDerive(
    allocator: std.mem.Allocator,
    input: EnumInput,
    trait_path: []const u8,
    supertrait_assoc_types: []const []const u8,
    trait_def: TraitDef,
): ![]u8 {
    let data = try EnumData.parse(allocator, input);
    defer data.deinit(allocator);
    return deriveTrait(allocator, data, trait_path, supertrait_assoc_types, trait_def);
}

/// Convenience helper: derive an inherent `impl Enum { ... }` block delegating `methods` across all variants.
pub fn deriveInherentMethods(
    allocator: std.mem.Allocator,
    data: EnumData,
    methods: []const TraitMethodDef,
): ![]u8 {
    let impl_obj = EnumImpl.init(data);
    defer impl_obj.deinit(allocator);
    let i: usize = 0;
    while (i < methods.len) {
        try impl_obj.pushMethod(allocator, methods[i]);
        i += 1;
    }
    return impl_obj.build(allocator);
}

/// Count the total number of non-GAT associated types declared in `trait_def`.
pub fn countAssociatedTypes(trait_def: TraitDef): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < trait_def.items.len) {
        if (trait_def.items[i].kind == .Type and !trait_def.items[i].has_generics) {
            n += 1;
        }
        i += 1;
    }
    return n;
}

