[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# async-attributes

> Version: `1.1.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Async Rust attribute polyfills (#[async_std::main], #[async_std::test], #[async_std::bench]) code generator (migrated from crates.io/async-attributes)

## Install & Import

```bash
cap add async-attributes
```

```cp
import { expandMain } from "async-attributes";
```

## Core Exported API

- `export class AsyncFnDecl`
- `export fn expandMain(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandTest(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn expandBench(allocator: std.mem.Allocator, decl: AsyncFnDecl): ![]u8;`
- `export fn compileErrorMessage(err_code: AsyncAttrError): &[]u8;`
- `export fn appendVis(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, vis: &[]u8): !void;`
- `export fn appendRet(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, ret: &[]u8): !void;`
- `export fn appendAttrs(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, attrs: &[]&[]u8, indent: &[]u8): !void;`
