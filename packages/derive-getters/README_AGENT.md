# derive-getters@0.5.0 (Agent Quickref)

> Simple boilerplate #[derive(Getters)] and #[derive(Dissolve)] generator (CP port of crates.io/derive-getters) | License: MIT
> Import: `import { ... } from "derive-getters";` | Full types: `src/index.d.cp`

## Functions
- `export fn getters(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn gettersAutoCopy(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn dissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn deriveBoth(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8;`
- `export fn countGeneratedGetters(input: DeriveInput): usize;`
