# instability@0.3.14 (Agent Quickref)

> API stability attribute expansion and documentation generator (#[unstable], #[stable]) for public items (migrated from crates.io/instability) | License: MIT
> Import: `import { ... } from "instability";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Visibility`
- `export enum ItemKind`

## Functions
- `export fn parseAttributeArgs(raw: &[]u8): !ParsedAttrArgs;`
- `export fn appendDocAttr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), doc: &[]u8): !void;`
