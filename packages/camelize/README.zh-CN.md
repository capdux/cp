[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# camelize

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Recursively transform key strings to camel-case (pure CP 1:1 port of npm camelize).

## 安装与导入

```bash
cap add camelize
```

```cp
import { isWordChar } from "camelize";
```

## 核心导出 API

- `export fn isWordChar(c: u8): bool;`
- `export fn camelCase(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn walk(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`
- `export fn camelize(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`camelize@1.0.1`)，许可证：MIT
