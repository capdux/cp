[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# detect-node

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detect Node.JS (as opposite to browser environment) (reliable) (npm detect-node 1:1 port in pure CP)

## 安装与导入

```bash
cap add detect-node
```

```cp
import { detectCompileTimeNode } from "detect-node";
```

## 核心导出 API

- `export fn detectCompileTimeNode(): bool;`
- `export fn detectNodeFromTag(objectTag: &[]u8): bool;`
- `export fn detectNodeFromEnv(hasProcess: bool, processTag: (&[]u8)?): bool;`
- `export fn detectNode(): bool;`
- `export fn detectBrowserEntry(): bool;`
