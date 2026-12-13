# derive-utils@0.16.0 (Agent Quickref)

> Procedural macro helper for deriving traits on enums by delegating to variants (CP port of crates.io/derive_utils) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "derive-utils";` | Full types: `src/index.d.cp`

## Functions
- `export fn quickDerive(allocator: std.mem.Allocator, input: EnumInput, trait_path: &[]u8, supertrait_assoc_types: &[]&[]u8, trait_def: TraitDef): ![]u8;`
- `export fn deriveInherentMethods(allocator: std.mem.Allocator, data: EnumData, methods: &[]TraitMethodDef): ![]u8;`
- `export fn countAssociatedTypes(trait_def: TraitDef): usize;`
