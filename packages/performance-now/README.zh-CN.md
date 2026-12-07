[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# performance-now

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Implements performance.now (based on cap:perf monotonic nanosecond clock)

## 安装与导入

```bash
cap add performance-now
```

```cp
import { ensureInitialized } from "performance-now";
```

## 核心导出 API

- `export fn ensureInitialized(): u64;`
- `export fn now(): f64;`
- `export fn nowNs(): u64;`
- `export fn nowWithClock(clock: &PerfClock, origin_ns: u64): f64;`
