# ascii-canvas@4.0.0 (Agent Quickref)

> Simple canvas for drawing box-drawing lines and ANSI-styled text with shifted/styled views in pure CP (ported 1:1 from Rust ascii-canvas 4.0.0) | License: Apache-2.0/MIT
> Import: `import { ... } from "ascii-canvas";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TermColor`
- `export enum TermAttr`

## Functions
- `export fn ansiFgCode(color: TermColor): &[]u8;`
- `export fn ansiBgCode(color: TermColor): &[]u8;`
- `export fn ansiAttrCode(a: TermAttr): &[]u8;`
- `export fn boxCharForDirs(dirs: u8): u21;`
- `export fn dirsForBoxChar(ch: u21): u8?;`
- `export fn addDirs(old_ch: u21, new_dirs: u8): u21;`
