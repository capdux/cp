[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# maybe-async

> Version: `0.2.11` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unify sync and async implementations by stripping async/await keywords, unwrapping AFIT Future return types, and gating sync_impl/async_impl/test attributes (migrated from crates.io/maybe-async)

## Install & Import

```bash
cap add maybe-async
```

```cp
import { detectItemTarget } from "maybe-async";
```

## Core Exported API

- `export class BuildMode`
- `export enum ItemTarget`
- `export class AsyncTestCase`
- `export class TestConfig`
- `export enum AttrKind`
- `export class ModuleItem`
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
