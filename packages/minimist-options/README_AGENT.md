# minimist-options@4.1.0 (Agent Quickref)

> Ergonomic option schema normalizer for minimist (string, boolean, number, array, alias, default, stopEarly, arguments). | License: MIT
> Import: `import { ... } from "minimist-options";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DefaultKind`

## Functions
- `export fn isAvailableType(t: string): bool;`
- `export fn isArrayType(t: string): bool;`
- `export fn resolveDefaultType(v: DefaultValue): string;`
- `export fn normalizeExpectedType(type_name: string, default_val: DefaultValue): string;`
- `export fn buildOptions(alloc: std.mem.Allocator, input: BuildOptionsInput): !MinimistOptions;`
