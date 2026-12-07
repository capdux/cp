# tinyqueue@3.0.0 (Agent Quickref)

> The smallest and simplest priority queue (binary min-heap) | License: ISC
> Import: `import { ... } from "tinyqueue";` | Full types: `src/index.d.cp`

## Functions
- `export fn defaultCompare(comptime T: type, a: T, b: T): i32;`
- `export fn TinyQueue(comptime T: type, comptime compare: (T, T) => i32): type;`
