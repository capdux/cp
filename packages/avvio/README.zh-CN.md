[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# avvio

> 版本：`10.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Asynchronous plugin loading with dependency ordering, encapsulation, lifecycle hooks, and TimeTree profiling

## 安装与导入

```bash
cap add avvio
```

```cp
import { avvio } from "avvio";
```

## 核心导出 API

- `export enum EventKind`
- `export fn avvio(alloc: std.mem.Allocator, opts: BootOptions): !&mut Boot;`
