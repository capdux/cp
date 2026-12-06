# stable-hash@0.0.6 (Agent Quickref)

> Deterministic stable hash for arbitrary JS/JSON values (SWR/Vercel) — 1:1 port of npm/stable-hash | License: MIT
> Import: `import { ... } from "stable-hash";` | Full types: `src/index.d.cp`

## Functions
- `export fn isUndefined(val: Value): bool;`
- `export fn sortIndicesByKey(entries: &[]ObjectEntry, indices: []usize);`
- `export fn jsonStringify(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn stableHash(allocator: std.mem.Allocator, val: Value): ![]u8;`
