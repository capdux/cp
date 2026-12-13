// Type definitions for CP

import { EnumData, EnumInput } from "./ast.cp";
import { EnumImpl, TraitDef, TraitMethodDef, deriveTrait } from "./parse.cp";
export fn quickDerive(allocator: std.mem.Allocator, input: EnumInput, trait_path: &[]u8, supertrait_assoc_types: &[]&[]u8, trait_def: TraitDef): ![]u8;
export fn deriveInherentMethods(allocator: std.mem.Allocator, data: EnumData, methods: &[]TraitMethodDef): ![]u8;
export fn countAssociatedTypes(trait_def: TraitDef): usize;
