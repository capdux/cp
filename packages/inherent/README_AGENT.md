# inherent@1.0.14 (Agent Quickref)

> Attribute macro expander making trait impl methods callable inherently on Self without importing the trait (migrated from crates.io/inherent) | License: MIT OR Apache-2.0
> Import: `import { ... } from "inherent";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ReceiverKind`

## Functions
- `export fn expandInherent(allocator: std.mem.Allocator, trait_impl: TraitImpl): ![]u8;`
- `export fn formatForwardingMethod(allocator: std.mem.Allocator, trait_path: &[]u8, m: TraitMethod): ![]u8;`
- `export fn formatTraitImplMethod(allocator: std.mem.Allocator, m: TraitMethod): ![]u8;`
- `export fn appendMethodSignature(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), m: TraitMethod): !void;`
- `export fn formatImplHeader(allocator: std.mem.Allocator, generics: &[]u8, trait_path: (&[]u8)?, self_ty: &[]u8, where_clause: &[]u8): ![]u8;`
- `export fn validateEmptyArgs(raw_args: &[]u8): !void;`
