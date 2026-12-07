[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# limiter

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A generic rate limiter for the web and node.js. Useful for API clients, web crawling, or other tasks that need to be throttled

## 安装与导入

```bash
cap add limiter
```

```cp
import { getMilliseconds } from "limiter";
```

## 核心导出 API

- `export fn getMilliseconds(): f64;`
- `export fn clampWaitMs(ms: f64): u64;`
- `export fn wait(ms: f64);`
- `export fn validateTokens(value: f64, name: &[]u8): void ! LimiterError;`
