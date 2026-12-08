# profiling-procmacros@1.0.18 (Agent Quickref)

> Function and impl-block profiling instrumentation attribute expander (#[function], #[all_functions], #[skip]) for Puffin, Tracy, Optick, Superluminal, and Tracing (migrated from crates.io/profiling-procmacros) | License: MIT OR Apache-2.0
> Import: `import { ... } from "profiling-procmacros";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ProfilerBackend`

## Functions
- `export fn wrapBody(allocator: std.mem.Allocator, backend: ProfilerBackend, body: &[]u8, instrumented_name: &[]u8): ![]u8;`
- `export fn expandFunction(allocator: std.mem.Allocator, backend: ProfilerBackend, fn_name: &[]u8, signature: &[]u8, body: &[]u8): ![]u8;`
- `export fn expandSkip(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;`
- `export fn expandAllFunctions(allocator: std.mem.Allocator, backend: ProfilerBackend, struct_name: &[]u8, methods: &[]ImplMethod): ![]u8;`
- `export fn isProfilingSkipAttr(attr_path: &[]u8): bool;`
