[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# abstract-logging

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

No-op structured logger interface (fatal, error, warn, info, debug, trace, child, levels)

## 安装与导入

```bash
cap add abstract-logging
```

```cp
import { noop } from "abstract-logging";
```

## 核心导出 API

- `export enum LogLevel`
- `export fn noop(_: &[]u8);`
- `export fn create(): AbstractLogger;`
