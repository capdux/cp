[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# get-value

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safely retrieve nested properties from JSON object/array trees using dot-notation paths in pure CP (1:1 port of jonschlinkert/get-value)

## 安装与导入

```bash
cap add get-value
```

```cp
import { isValidObject } from "get-value";
```

## 核心导出 API

- `export fn isValidObject(v: std.json.Value): bool;`
- `export fn isValidKey(key: &[]u8, target: std.json.Value, options: GetOptions): bool;`
- `export fn lookupProp(target: std.json.Value, key: &[]u8): std.json.Value?;`
- `export fn joinTwo(alloc: std.mem.Allocator, a: &[]u8, join_char: &[]u8, b: &[]u8): ![]u8;`
- `export fn getValueSegments(alloc: std.mem.Allocator, target_in: std.json.Value, segs: &[]&[]u8, options: GetOptions): !std.json.Value?;`
- `export fn getValue(alloc: std.mem.Allocator, target: std.json.Value, path: &[]u8, options: GetOptions): !std.json.Value?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`get-value@4.1.0`)，许可证：MIT
