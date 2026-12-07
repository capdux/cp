# num-order@1.2.0 (Agent Quickref)

> Numerically consistent cross-type Eq, Ord, and Hash across signed/unsigned ints, floats, rationals, and complex numbers — 1:1 port of crates.io/num-order | License: Apache-2.0
> Import: `import { ... } from "num-order";` | Full types: `src/index.d.cp`

## Functions
- `export fn NumOrd(comptime T: type): type;`
- `export fn sortNums(comptime T: type, items: []T);`
- `export fn minNum(comptime T: type, a: T, b: T): T;`
- `export fn maxNum(comptime T: type, a: T, b: T): T;`
- `export fn clampNum(comptime T: type, val: T, lo: T, hi: T): T;`
