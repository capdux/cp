# json-stringify-safe@5.0.1 (Agent Quickref)

> Like JSON.stringify, but doesn't blow up on circular references | License: ISC
> Import: `import { ... } from "json-stringify-safe";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum JsonKind`
- `export enum ReplacementKind`

## Functions
- `export fn getSerialize(replacer: ReplacerFn?, cycle_replacer: CycleReplacerFn?): Serializer;`
- `export fn stringify(alloc: std.mem.Allocator, root: &JsonNode, opts: StringifyOptions): ![]u8;`
- `export fn stringifyCompact(alloc: std.mem.Allocator, root: &JsonNode): ![]u8;`
- `export fn stringifyPretty(alloc: std.mem.Allocator, root: &JsonNode, spaces: usize): ![]u8;`
