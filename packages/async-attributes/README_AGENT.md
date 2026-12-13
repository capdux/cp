# async-attributes@1.1.2 (Agent Quickref)

> Async Rust attribute polyfills (#[async_std::main], #[async_std::test], #[async_std::bench]) code generator (migrated from crates.io/async-attributes) | License: MIT OR Apache-2.0
> Import: `import { ... } from "async-attributes";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class AsyncFnDecl`

## Functions
- `export fn expandMain(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandTest(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandBench(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn compileErrorMessage(err_code: AsyncAttrError): &[]u8;`
- `export fn appendVis(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, vis: &[]u8): !void;`
- `export fn appendRet(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, ret: &[]u8): !void;`
- `export fn appendAttrs(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, attrs: &[]&[]u8, indent: &[]u8): !void;`
