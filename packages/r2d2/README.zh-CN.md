[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# r2d2

> 版本：`0.8.10` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A generic, thread-safe connection pool (Pool, Builder, PooledConnection, State, Config, Extensions, HandleEvent) — 1:1 port of crates.io/r2d2

## 安装与导入

```bash
cap add r2d2
```

```cp
import { Conn } from "r2d2";
```

## 核心导出 API

- `export enum PoolError`
- `export fn Conn(comptime C: type): type;`
- `export fn IdleConn(comptime C: type): type;`
- `export fn PooledConnection(comptime M: type): type;`
- `export fn Pool(comptime M: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`r2d2@0.8.10`)，许可证：MIT/Apache-2.0
