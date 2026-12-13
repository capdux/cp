# impl-trait-for-tuples@0.2.3 (Agent Quickref)

> Attribute macro engine to implement traits for tuples in full-automatic and semi-automatic modes (CP port of crates.io/impl-trait-for-tuples) | License: Apache-2.0/MIT
> Import: `import { ... } from "impl-trait-for-tuples";` | Full types: `src/index.d.cp`

## Functions
- `export fn implForTuplesFull(allocator: std.mem.Allocator, args: &[]u8, def: TraitDef): ![]u8;`
- `export fn implForTuplesSemi(allocator: std.mem.Allocator, args: &[]u8, def: SemiImplDef): ![]u8;`
