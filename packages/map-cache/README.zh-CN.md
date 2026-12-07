[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# map-cache

> 版本：`0.2.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Basic cache object for storing key-value pairs (pure CP 1:1 port of npm map-cache).

## 安装与导入

```bash
cap add map-cache
```

```cp
import { isProtoKey } from "map-cache";
```

## 核心导出 API

- `export fn isProtoKey(key: &[]u8): bool;`
- `export fn MapCache(comptime V: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`map-cache@0.2.2`)，许可证：MIT
