# pollster@1.0.3 (Agent Quickref)

> Synchronously block the thread until a future completes (1:1 port of crates.io/pollster) | License: MIT OR Apache-2.0
> Import: `import { ... } from "pollster";` | Full types: `src/index.d.cp`

## Functions
- `export fn Poll(comptime T: type): type;`
- `export fn Ready(comptime T: type): type;`
- `export fn blockOn(comptime T: type, fut_ptr: auto): T;`
