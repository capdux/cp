[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-reference

> 版本：`3.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Determine whether an AST node is a reference. (npm is-reference 1:1 port in pure CP)

## 安装与导入

```bash
cap add is-reference
```

```cp
import { isReference } from "is-reference";
```

## 核心导出 API

- `export enum NodeType`
- `export fn isReference(node: &Node, parent: (&Node)?): bool;`
