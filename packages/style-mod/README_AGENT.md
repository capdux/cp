# style-mod@4.1.5 (Agent Quickref)

> Scoped CSS rule generator with selector prefixing, & nesting expansion, @media/@keyframes handling, and stylesheet mount model | License: MIT
> Import: `import { ... } from "style-mod";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum StyleEntryKind`

## Functions
- `export fn splitSelector(alloc: std.mem.Allocator, selector: &[]u8): ![][]u8;`
- `export fn freeSlices(alloc: std.mem.Allocator, slices: [][]u8);`
- `export fn formatPropName(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn expandAmpersand(alloc: std.mem.Allocator, prop: &[]u8, parents: &[]&[]u8): ![][]u8;`
- `export fn renderRule(alloc: std.mem.Allocator, selectors: &[]&[]u8, entries: &[]StyleEntry, is_empty_at: bool, target: &mut std.ArrayList([]u8), is_keyframes: bool, opts: StyleOptions): !void;`
