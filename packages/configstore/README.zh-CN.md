[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# configstore

> 版本：`8.0.0` | 许可证：`BSD-2-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Easily load and persist JSON config without thinking about where and how (npm/configstore 1:1 port in pure CP)

## 安装与导入

```bash
cap add configstore
```

```cp
import { isSafeFilename } from "configstore";
```

## 核心导出 API

- `export fn isSafeFilename(id: &[]u8): bool;`
- `export fn getConfigDirectory(allocator: std.mem.Allocator, id: &[]u8, global_config_path: bool): ![]u8;`
- `export fn emptyObject(): JsonValue;`
- `export fn lookupDot(root: JsonValue, key: &[]u8): JsonValue?;`
- `export fn setDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8, value: JsonValue): !JsonValue;`
- `export fn deleteDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8): !JsonValue;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`configstore@8.0.0`)，许可证：BSD-2-Clause
