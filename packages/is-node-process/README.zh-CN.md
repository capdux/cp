[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-node-process

> 版本：`1.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Reliably determines if the code is running in Node.js (npm is-node-process 1:1 port in pure CP)

## 安装与导入

```bash
cap add is-node-process
```

```cp
import { isNodeProcessWith } from "is-node-process";
```

## 核心导出 API

- `export fn isNodeProcessWith(env: RuntimeEnv): bool;`
- `export fn isNodeProcess(): bool;`
