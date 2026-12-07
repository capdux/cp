# fault@2.0.1 (Agent Quickref)

> Create formatted errors with printf-like placeholders (pure CP 1:1 port of npm fault). | License: MIT
> Import: `import { ... } from "fault";` | Full types: `src/index.d.cp`

## Functions
- `export fn appendArg(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, arg: FaultArg): !void;`
- `export fn formatMessage(alloc: std.mem.Allocator, fmt: (&[]u8)?, values: &[]FaultArg): ![]u8;`
- `export fn create(constructor_name: &[]u8): FaultFactory;`
