# parse-srcset@1.0.2 (Agent Quickref)

> WHATWG HTML srcset attribute parser in pure CP (1:1 port of albell/parse-srcset) | License: MIT
> Import: `import { ... } from "parse-srcset";` | Full types: `src/index.d.cp`

## Functions
- `export fn isSpace(c: u8): bool;`
- `export fn isValidNonNegativeInteger(s: &[]u8): bool;`
- `export fn isValidFloatingPoint(s: &[]u8): bool;`
- `export fn stripTrailingCommas(s: &[]u8): &[]u8;`
- `export fn parseSrcset(alloc: std.mem.Allocator, input: &[]u8): ![]SrcsetCandidate;`
