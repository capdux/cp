# sealed@0.7.0 (Agent Quickref)

> Sealed trait pattern attribute expander (#[sealed], #[sealed(erase)], #[sealed(pub(crate))]) (migrated from crates.io/sealed) | License: MIT OR Apache-2.0
> Import: `import { ... } from "sealed";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum SealVisibility`

## Functions
- `export fn sealModuleName(allocator: std.mem.Allocator, trait_ident: &[]u8): ![]u8;`
- `export fn expandSealedTrait(allocator: std.mem.Allocator, decl: TraitDecl, args: TraitArguments): ![]u8;`
- `export fn expandSealedImpl(allocator: std.mem.Allocator, decl: ImplDecl): ![]u8;`
- `export fn lastDoubleColon(s: &[]u8): usize?;`
- `export fn findTopLevelComma(s: &[]u8, start: usize): usize?;`
