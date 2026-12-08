[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# maybe-async

> 版本：`0.2.11` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unify sync and async implementations by stripping async/await keywords, unwrapping AFIT Future return types, and gating sync_impl/async_impl/test attributes (migrated from crates.io/maybe-async)

## 安装与导入

```bash
cap add maybe-async
```

```cp
import { detectItemTarget } from "maybe-async";
```

## 核心导出 API

- `export enum ItemTarget`
- `export enum AttrKind`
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
