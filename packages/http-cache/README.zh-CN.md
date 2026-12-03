[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# http-cache

> 版本：`0.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

RFC 9111 HTTP caching engine for CP with disk sharded persistence, in-memory store, Vary negotiation, Range/206 synthesis, Cache-Control directives, 304 revalidation, and LRU eviction.

## 安装与导入

```bash
cap add http-cache
```

```cp
import { example } from "http-cache";
```
