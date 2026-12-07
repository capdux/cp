# ascii-utils@0.9.3 (Agent Quickref)

> ASCII character classification, control-character table, and printable validation utilities (1:1 port of crates.io/ascii_utils, backed by cap:ascii) | License: MPL-2.0
> Import: `import { ... } from "ascii-utils";` | Full types: `src/index.d.cp`

## Functions
- `export fn checkAsciiPrintable(name: &[]u8): AsciiError?;`
- `export fn isAscii(s: &[]u8): bool;`
- `export fn isAlnum(b: u8): bool;`
- `export fn isHexDigit(b: u8): bool;`
- `export fn trimStart(s: &[]u8): &[]u8;`
- `export fn trimEnd(s: &[]u8): &[]u8;`
- `export fn trim(s: &[]u8): &[]u8;`
- `export fn toLowerByte(b: u8): u8;`
- `export fn toUpperByte(b: u8): u8;`
- `export fn toLower(s: &[]u8, out: []u8): usize;`
- `export fn toUpper(s: &[]u8, out: []u8): usize;`
- `export fn eqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
