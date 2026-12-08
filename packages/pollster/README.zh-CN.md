[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pollster

> 版本：`1.0.3` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Synchronously block the thread until a future completes (1:1 port of crates.io/pollster)

## 安装与导入

```bash
cap add pollster
```

```cp
import { Poll } from "pollster";
```

## 核心导出 API

- `export fn Poll(comptime T: type): type;`
- `export fn Ready(comptime T: type): type;`
- `export fn blockOn(comptime T: type, fut_ptr: auto): T;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`pollster@1.0.3`)，许可证：MIT OR Apache-2.0
