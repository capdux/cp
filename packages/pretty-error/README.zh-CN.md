[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pretty-error

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

See node.js / stack-trace errors with less clutter, ANSI colors, skip/alias/filter rules

## 安装与导入

```bash
cap add pretty-error
```

```cp
import { stripModuleExportsFilter } from "pretty-error";
```

## 核心导出 API

- `export fn stripModuleExportsFilter(alloc: std.mem.Allocator, item: &mut TraceItem, idx: usize);`
- `export fn replaceFirst(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): []u8 ! AnyErr;`
