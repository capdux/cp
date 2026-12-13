# ipconfig@0.3.5 (Agent Quickref)

> Network adapter IP/DNS/gateway/prefix inspection and computer DNS settings (CP port of crates.io/ipconfig) | License: MIT OR Apache-2.0
> Import: `import { ... } from "ipconfig";` | Full types: `src/index.d.cp`

## Functions
- `export fn getAdapters(allocator: std.mem.Allocator): ![]Adapter;`
- `export fn freeAdapters(allocator: std.mem.Allocator, adapters: []Adapter);`
