[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nuid

> 版本：`0.7.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A highly performant unique identifier generator.

## 安装与导入

```bash
cap add nuid
```

```cp
import { acquireGlobalLock } from "nuid";
```

## 核心导出 API

- `export fn acquireGlobalLock();`
- `export fn releaseGlobalLock();`
- `export fn next(): NUIDStr;`
