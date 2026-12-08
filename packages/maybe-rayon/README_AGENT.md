# maybe-rayon@0.1.1 (Agent Quickref)

> Either acts as rayon or creates a single-threaded facade with ThreadPool, Scope, join, and parallel iterator/slice adapters | License: MIT
> Import: `import { ... } from "maybe-rayon";` | Full types: `src/index.d.cp`

## Functions
- `export fn scope(comptime R: type, op: (&mut Scope) => R): R;`
- `export fn scopeWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: (&mut Scope, Ctx) => R): R;`
- `export fn parForEach(comptime T: type, slice: &[]T, f: (T) => void);`
- `export fn parMap(comptime T: type, comptime U: type, slice: &[]T, out: []U, f: (T) => U): usize;`
