# interpolate-name@0.2.4 (Agent Quickref)

> Procedural macro expanders for #[interpolate_name] and #[interpolate_test] (CP port of crates.io/interpolate_name) | License: MIT
> Import: `import { ... } from "interpolate-name";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class ParsedFnHeader`
- `export class PartitionedAttrs`

## Functions
- `export fn isIdentChar(c: u8): bool;`
- `export fn parseFnAttrsAndName(item: &[]u8): !ParsedFnHeader;`
- `export fn fnName(item: &[]u8): !&[]u8;`
- `export fn partitionFnAttributes(allocator: std.mem.Allocator, item: &[]u8): !PartitionedAttrs;`
- `export fn interpolateName(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
- `export fn interpolateTest(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;`
