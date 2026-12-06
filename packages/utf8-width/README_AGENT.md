# utf8-width@0.1.9 (Agent Quickref)

> Determine the width of a UTF-8 character by providing its first byte (RFC 3629) — 1:1 port of crates.io/utf8-width | License: MIT
> Import: `import { ... } from "utf8-width";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWidth1(byte: u8): bool;`
- `export fn isWidth2(byte: u8): bool;`
- `export fn isWidth3(byte: u8): bool;`
- `export fn isWidth4(byte: u8): bool;`
- `export fn isWidth0(byte: u8): bool;`
- `export fn getWidth(byte: u8): usize;`
- `export fn getWidthAssumeValid(byte: u8): usize;`
