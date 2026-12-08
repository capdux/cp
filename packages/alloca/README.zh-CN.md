[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# alloca

> 版本：`0.4.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Scoped stack buffer allocation (withAlloca / withAllocaZeroed / alloca) in pure CP (1:1 port of crates.io/alloca)

## 安装与导入

```bash
cap add alloca
```

```cp
import { withAlloca } from "alloca";
```

## 核心导出 API

- `export fn withAlloca(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn withAllocaZeroed(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn alloca(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`
- `export fn allocaZeroed(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`alloca@0.4.0`)，许可证：MIT
