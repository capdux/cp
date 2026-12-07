[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# serialize-to-javascript

> 版本：`0.1.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

XSS-safe JavaScript literal serializer and template renderer (Serialized, Options, RawValue, serialize, raw, jsonEscape, renderTemplate) — 1:1 port of crates.io/serialize-to-javascript

## 安装与导入

```bash
cap add serialize-to-javascript
```

```cp
import { estimatedCapacity } from "serialize-to-javascript";
```

## 核心导出 API

- `export fn estimatedCapacity(json_val: RawValue, options: Options): usize;`
- `export fn escapeJsonParse(alloc: std.mem.Allocator, json_val: RawValue, options: Options): Serialized ! SerializeError;`
- `export fn jsonEscape(alloc: std.mem.Allocator, input: &[]u8): []u8 ! SerializeError;`
- `export fn raw(alloc: std.mem.Allocator, js_code: &[]u8): Serialized ! SerializeError;`
- `export fn serialize(alloc: std.mem.Allocator, value: auto, options: Options): Serialized ! SerializeError;`
- `export fn toJsonString(alloc: std.mem.Allocator, value: auto): []u8 ! SerializeError;`
- `export fn quoteToOwnedJson(alloc: std.mem.Allocator, s: &[]u8): []u8 ! SerializeError;`
- `export fn renderTemplate(alloc: std.mem.Allocator, template: &[]u8, fields: &[]TemplateField, options: Options): Serialized ! SerializeError;`
- `export fn replaceAllAlloc(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, repl: &[]u8): []u8 ! SerializeError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`serialize-to-javascript@0.1.2`)，许可证：MIT OR Apache-2.0
