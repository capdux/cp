[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jsonpath-plus

> 版本：`11.3.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Analyse, transform, and selectively extract data from JSON documents using JSONPath with extended operators, safe script evaluation, and JSON Pointer conversion

## 安装与导入

```bash
cap add jsonpath-plus
```

```cp
import { cloneAppendSeg } from "jsonpath-plus";
```

## 核心导出 API

- `export fn cloneAppendSeg(arena: std.mem.Allocator, base: &[]&[]u8, seg: &[]u8): !&[]&[]u8;`
- `export fn cloneAppendParent(arena: std.mem.Allocator, base: &[]&std.json.Value, p: &std.json.Value): !&[]&std.json.Value;`
- `export fn cloneJsonIntoArena(arena: std.mem.Allocator, jv: std.json.Value): !std.json.Value;`
