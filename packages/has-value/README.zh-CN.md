[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# has-value

> 版本：`2.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns true if a nested property value exists on an object, false if empty (1:1 port of jonschlinkert/has-value)

## 安装与导入

```bash
cap add has-value
```

```cp
import { isObject } from "has-value";
```

## 核心导出 API

- `export fn isObject(val: std.json.Value): bool;`
- `export fn hasValue(alloc: std.mem.Allocator, obj: std.json.Value, path: &[]u8, options: HasValueOptions): !bool;`
- `export fn hasValueSegments(alloc: std.mem.Allocator, obj: std.json.Value, segs: &[]&[]u8, options: HasValueOptions): !bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`has-value@2.0.2`)，许可证：MIT
