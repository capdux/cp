[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# metro-cache-key

> 版本：`0.88.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compute deterministic MD5 cache keys across an ordered list of files reusing cap:fs and cap:crypto (migrated from npm/metro-cache-key@0.88.1)

## 安装与导入

```bash
cap add metro-cache-key
```

```cp
import { getCacheKey } from "metro-cache-key";
```

## 核心导出 API

- `export fn getCacheKey(allocator: std.mem.Allocator, files: &[]&[]u8): ![]u8;`
