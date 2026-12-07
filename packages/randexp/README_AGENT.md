# randexp@0.7.0 (Agent Quickref)

> Create random strings that match a given regular expression. | License: MIT
> Import: `import { ... } from "randexp";` | Full types: `src/index.d.cp`

## Functions
- `export fn flipCase(ch: u8): u8;`
- `export fn addShorthand(set: &mut CharRange, esc: u8): bool;`
- `export fn decodeEscape(pat: string, idx: &mut usize): u8;`
- `export fn randexp(alloc: std.mem.Allocator, pattern: string, flags: string): ![]u8;`
