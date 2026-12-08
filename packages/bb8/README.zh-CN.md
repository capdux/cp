[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# bb8

> 版本：`0.9.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Full-featured generic connection pool with FIFO/LIFO queue strategies, idle/lifetime reaping, health validation, connection customization, and atomic statistics — 1:1 pure CP port of crates.io/bb8

## 安装与导入

```bash
cap add bb8
```

```cp
import { PooledConnection } from "bb8";
```

## 核心导出 API

- `export fn PooledConnection(comptime M: type): type;`
- `export fn PoolGetResult(comptime M: type): type;`
- `export fn PoolBuildResult(comptime M: type): type;`
- `export fn Builder(comptime M: type): type;`
- `export fn Pool(comptime M: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`bb8@0.9.1`)，许可证：MIT
