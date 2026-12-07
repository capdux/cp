# yoctocolors-cjs@2.1.3 (Agent Quickref)

> The smallest and fastest command-line coloring package on the internet (CJS port) | License: MIT
> Import: `import { ... } from "yoctocolors-cjs";` | Full types: `src/index.d.cp`

## Functions
- `export fn hasColors(): bool;`
- `export fn setHasColors(enabled: bool?);`
- `export fn formatWith(alloc: std.mem.Allocator, open: u8, close: u8, input: &[]u8, enabled: bool): ![]u8;`
- `export fn format(alloc: std.mem.Allocator, open: u8, close: u8, input: &[]u8): ![]u8;`
- `export fn reset(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bold(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn dim(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn italic(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn underline(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn overline(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn inverse(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn hidden(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn strikethrough(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn black(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn red(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn green(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn yellow(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn blue(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn magenta(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn cyan(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn white(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn gray(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgBlack(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgRed(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- *(+21 more in `src/index.d.cp`)*
