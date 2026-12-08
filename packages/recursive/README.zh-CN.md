[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# recursive

> 版本：`0.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Stack-safe recursive execution helpers and atomic stack-size thresholds in pure CP (1:1 port of crates.io/recursive)

## 安装与导入

```bash
cap add recursive
```

```cp
import { setMinimumStackSize } from "recursive";
```

## 核心导出 API

- `export fn setMinimumStackSize(bytes: usize);`
- `export fn getMinimumStackSize(): usize;`
- `export fn setStackAllocationSize(bytes: usize);`
- `export fn getStackAllocationSize(): usize;`
- `export fn resetDefaults();`
- `export fn setMaxRecursionDepth(depth: usize);`
- `export fn getMaxRecursionDepth(): usize;`
- `export fn maybeGrow(comptime R: type, ctx: auto, callback: &(@TypeOf(ctx)) => R): R;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`recursive@0.1.1`)，许可证：MIT
