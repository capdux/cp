# collapse-white-space@2.1.0 (Agent Quickref)

> Replace multiple white-space characters with a single space | License: MIT
> Import: `import { ... } from "collapse-white-space";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Style`

## Functions
- `export fn isJsUnicodeSpace(cp: u32): bool;`
- `export fn matchWhitespaceAt(value: string, pos: usize, style: Style): usize;`
- `export fn replaceLineEnding(run: string): string;`
- `export fn replaceRun(run: string, start: usize, end: usize, total_len: usize, options: Options): string;`
- `export fn collapseWhiteSpace(allocator: std.mem.Allocator, value: string, options: Options): ![]u8;`
