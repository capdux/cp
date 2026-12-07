[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# delegates

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Property and method delegation builder (method, access, getter, setter, fluent)

## 安装与导入

```bash
cap add delegates
```

```cp
import { delegate } from "delegates";
```

## 核心导出 API

- `export enum DelegationKind`
- `export fn delegate(alloc: std.mem.Allocator, proto: &[]u8, target: &[]u8): Delegator;`
