[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nodrop

> 版本：`0.1.14` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A wrapper type to inhibit drop (destructor) with Flagged and Union variants — 1:1 port of crates.io/nodrop

## 安装与导入

```bash
cap add nodrop
```

```cp
import { typeNeedsDrop } from "nodrop";
```

## 核心导出 API

- `export enum FlagState`
- `export fn typeNeedsDrop(comptime T: type): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`nodrop@0.1.14`)，许可证：MIT/Apache-2.0
