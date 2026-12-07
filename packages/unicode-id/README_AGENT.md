# unicode-id@0.3.7 (Agent Quickref)

> Determine whether characters have the ID_Start or ID_Continue properties according to Unicode Standard Annex #31 | License: MIT OR Apache-2.0
> Import: `import { ... } from "unicode-id";` | Full types: `src/index.d.cp`

## Functions
- `export fn isIdStart(c: u21): bool;`
- `export fn isIdContinue(c: u21): bool;`
- `export fn isAsciiIdStart(b: u8): bool;`
- `export fn isAsciiIdContinue(b: u8): bool;`
- `export fn isValidIdentifier(s: &[]u8): bool;`
