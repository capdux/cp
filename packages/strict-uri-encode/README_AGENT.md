# strict-uri-encode@2.0.0 (Agent Quickref)

> A stricter URI encode adhering to RFC 3986 (pure CP 1:1 port of npm strict-uri-encode). | License: MIT
> Import: `import { ... } from "strict-uri-encode";` | Full types: `src/index.d.cp`

## Functions
- `export fn strictUriEncodeToBuf(str: &[]u8, out: []u8): usize;`
- `export fn strictUriEncode(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`
