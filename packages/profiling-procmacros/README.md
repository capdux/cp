[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# profiling-procmacros

> Version: `1.0.18` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Function and impl-block profiling instrumentation attribute expander (#[function], #[all_functions], #[skip]) for Puffin, Tracy, Optick, Superluminal, and Tracing (migrated from crates.io/profiling-procmacros)

## Install & Import

```bash
cap add profiling-procmacros
```

```cp
import { wrapBody } from "profiling-procmacros";
```

## Core Exported API

- `export enum ProfilerBackend`
- `export class ImplMethod`
- `export fn wrapBody(allocator: std.mem.Allocator, backend: ProfilerBackend, body: &[]u8, instrumented_name: &[]u8): ![]u8;`
- `export fn expandFunction(allocator: std.mem.Allocator, backend: ProfilerBackend, fn_name: &[]u8, signature: &[]u8, body: &[]u8): ![]u8;`
- `export fn expandSkip(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;`
- `export fn expandAllFunctions(allocator: std.mem.Allocator, backend: ProfilerBackend, struct_name: &[]u8, methods: &[]ImplMethod): ![]u8;`
- `export fn isProfilingSkipAttr(attr_path: &[]u8): bool;`
