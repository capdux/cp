# no-std-compat@0.4.1 (Agent Quickref)

> no_std compatibility prelude and core/alloc module re-exports in pure CP (1:1 port of crates.io/no-std-compat) | License: MIT
> Import: `import { ... } from "no-std-compat";` | Full types: `src/index.d.cp`

## Functions
- `export fn Vec(comptime T: type): type;`
- `export fn Box(comptime T: type): type;`
- `export fn Arc(comptime T: type): type;`
- `export fn noopPrint(msg: &[]u8);`
- `export fn dbgValue(comptime T: type, val: T): T;`
