# gix-pathspec@0.23.0 (Agent Quickref)

> Parse git path specifications and match paths — 1:1 port of crates.io/gix-pathspec | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-pathspec";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Case`
- `export enum SearchMode`

## Functions
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, default: Defaults): Pattern ! PathspecError;`
