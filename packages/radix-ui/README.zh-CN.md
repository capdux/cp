[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# radix-ui

> 版本：`1.8.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unified Radix UI accessible headless primitive registry and state machines (1:1 port of npm/radix-ui)

## 安装与导入

```bash
cap add radix-ui
```

```cp
import { findPrimitive } from "radix-ui";
```

## 核心导出 API

- `export enum Direction`
- `export enum CheckedState`
- `export enum Orientation`
- `export fn findPrimitive(name: &[]u8): PrimitiveSpec?;`
- `export fn hideOthers(state: &mut PrimitiveState);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`radix-ui@1.8.4`)，许可证：MIT
