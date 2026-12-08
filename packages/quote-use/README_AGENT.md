# quote-use@0.9.0 (Agent Quickref)

> Rewrite quoted Rust token streams with # use imports and core/std prelude qualification (migrated from crates.io/quote-use) | License: MIT
> Import: `import { ... } from "quote-use";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PreludeMode`

## Functions
- `export fn parseUseDirective(line: &[]u8): UseImport?;`
- `export fn expandQuoteUse(allocator: std.mem.Allocator, input: &[]u8, initial_prelude: PreludeMode): ![]u8;`
- `export fn qualifyIdentifiers(allocator: std.mem.Allocator, body: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): ![]u8;`
- `export fn lookupImport(ident: &[]u8, user_imports: &[]UseImport, prelude: PreludeMode): (&[]u8)?;`
- `export fn trailingSegment(p: &[]u8): &[]u8;`
- `export fn isIdentStart(ch: u8): bool;`
- `export fn isIdentCont(ch: u8): bool;`
