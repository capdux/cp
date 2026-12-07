[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# find-root

> 版本：`1.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Find the closest package directory by walking up parent directories

## 安装与导入

```bash
cap add find-root
```

```cp
import { defaultCheck } from "find-root";
```

## 核心导出 API

- `export fn defaultCheck(dir: &[]u8): bool;`
- `export fn findRoot(alloc: std.mem.Allocator, start: &[]u8): []u8 ! FindRootError;`
- `export fn findRootWithCheck(alloc: std.mem.Allocator, start: &[]u8, check: CheckFn): []u8 ! FindRootError;`
