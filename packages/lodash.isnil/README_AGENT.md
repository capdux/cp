# lodash.isnil@4.0.0 (Agent Quickref)

> Checks if a value is null or undefined (migrated from npm/lodash.isnil@4.0.0) | License: MIT
> Import: `import { ... } from "lodash.isnil";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum NilKind`

## Functions
- `export fn Nullable(comptime T: type): type;`
- `export fn isNil(comptime T: type, value: T?): bool;`
- `export fn isNilTagged(comptime T: type, value: Nullable(T)): bool;`
- `export fn isNilKind(kind: NilKind): bool;`
