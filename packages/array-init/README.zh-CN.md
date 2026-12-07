[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# array-init

> 版本：`2.1.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe wrapper for initializing fixed-size arrays — 1:1 port of crates.io/array-init

## 安装与导入

```bash
cap add array-init
```

```cp
import { needsDrop } from "array-init";
```

## 核心导出 API

- `export enum InitDirection`
- `export fn needsDrop(comptime T: type): bool;`
- `export fn DropSliceGuard(comptime Item: type, comptime N: usize): type;`
- `export fn arrayInit(comptime T: type, comptime N: usize, initializer: auto): [N]T;`
- `export fn array_init(comptime T: type, comptime N: usize, initializer: auto): [N]T;`
- `export fn arrayInitWithCtx(comptime T: type, comptime N: usize, ctx: auto, initializer: auto): [N]T;`
- `export fn fromIter(comptime T: type, comptime N: usize, iter_ptr: auto): [N]T?;`
- `export fn from_iter(comptime T: type, comptime N: usize, iter_ptr: auto): [N]T?;`
- `export fn fromIterReversed(comptime T: type, comptime N: usize, iter_ptr: auto): [N]T?;`
- `export fn from_iter_reversed(comptime T: type, comptime N: usize, iter_ptr: auto): [N]T?;`
- `export fn fromIterImpl(comptime T: type, comptime N: usize, comptime dir: InitDirection, iter_ptr: auto): [N]T?;`
- `export fn tryArrayInit(comptime T: type, comptime N: usize, initializer: auto): ![N]T;`
- `export fn try_array_init(comptime T: type, comptime N: usize, initializer: auto): ![N]T;`
- `export fn tryArrayInitWithCtx(comptime T: type, comptime N: usize, ctx: auto, initializer: auto): ![N]T;`
- `export fn tryArrayInitImpl(comptime T: type, comptime N: usize, comptime dir: InitDirection, initializer: auto): ![N]T;`
- `export fn tryArrayInitCtxImpl(comptime T: type, comptime N: usize, comptime dir: InitDirection, ctx: auto, initializer: auto): ![N]T;`
- `export fn mapArrayInit(comptime T: type, comptime U: type, comptime N: usize, source: &[N]U, mapper: auto): [N]T;`
- `export fn map_array_init(comptime T: type, comptime U: type, comptime N: usize, source: &[N]U, mapper: auto): [N]T;`
- `export fn mapArrayInitWithCtx(comptime T: type, comptime U: type, comptime N: usize, source: &[N]U, ctx: auto, mapper: auto): [N]T;`
- `export fn SliceIter(comptime T: type): type;`
