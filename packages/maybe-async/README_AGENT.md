# maybe-async@0.2.11 (Agent Quickref)

> Unify sync and async implementations by stripping async/await keywords, unwrapping AFIT Future return types, and gating sync_impl/async_impl/test attributes (migrated from crates.io/maybe-async) | License: MIT
> Import: `import { ... } from "maybe-async";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ItemTarget`
- `export enum AttrKind`

## Functions
- `export fn detectItemTarget(src: &[]u8): ItemTarget;`
- `export fn maybeAsync(allocator: std.mem.Allocator, mode: BuildMode, raw_arg: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn mustBeSync(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;`
- `export fn mustBeAsync(allocator: std.mem.Allocator, raw_arg: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn syncImpl(allocator: std.mem.Allocator, mode: BuildMode, item_src: &[]u8): ![]u8;`
- `export fn asyncImpl(allocator: std.mem.Allocator, mode: BuildMode, raw_arg: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn expandTest(allocator: std.mem.Allocator, cfg: TestConfig, test_fn_src: &[]u8): ![]u8;`
- `export fn transformModule(allocator: std.mem.Allocator, mode: BuildMode, items: &[]ModuleItem): ![]u8;`
- `export fn verifySyncClean(allocator: std.mem.Allocator, sync_code: &[]u8): !bool;`
- `export fn describeMode(mode: BuildMode): &[]u8;`
- `export fn convertAndVerifySync(allocator: std.mem.Allocator, async_src: &[]u8): ![]u8;`
- `export fn countAwaits(allocator: std.mem.Allocator, src: &[]u8): !usize;`
- `export fn countAsyncBlocks(allocator: std.mem.Allocator, src: &[]u8): !usize;`
