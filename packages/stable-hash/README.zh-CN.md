[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# stable-hash

> 版本：`0.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Deterministic stable hash for arbitrary JS/JSON values (SWR/Vercel) — 1:1 port of npm/stable-hash

## 安装与导入

```bash
cap add stable-hash
```

```cp
import { isUndefined } from "stable-hash";
```

## 核心导出 API

- `export fn isUndefined(val: Value): bool;`
- `export fn sortIndicesByKey(entries: &[]ObjectEntry, indices: []usize);`
- `export fn jsonStringify(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn stableHash(allocator: std.mem.Allocator, val: Value): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`stable-hash@0.0.6`)，许可证：MIT
