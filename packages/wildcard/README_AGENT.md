# wildcard@2.0.1 (Agent Quickref)

> Very simple wildcard matching for strings, arrays, and key-value maps | License: MIT
> Import: `import { ... } from "wildcard";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PartKind`

## Functions
- `export fn matchHere(pat: &[]u8, str: &[]u8): bool;`
- `export fn matchWildPart(pat: &[]u8, str: &[]u8): bool;`
- `export fn classifyPart(part: &[]u8): WildcardPart;`
- `export fn splitParts(alloc: std.mem.Allocator, text: &[]u8, sep: (&[]u8)?): ![]&[]u8;`
- `export fn wildcard(alloc: std.mem.Allocator, pattern: &[]u8, input: &[]u8, separator: (&[]u8)?): !([]&[]u8)?;`
