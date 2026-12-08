[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# serde-regex

> 版本：`1.2.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A serde wrapper that (de)serializes regexes as strings (1:1 port of crates.io/serde_regex)

## 安装与导入

```bash
cap add serde-regex
```

```cp
import { Serde } from "serde-regex";
```

## 核心导出 API

- `export fn Serde(comptime T: type): type;`
- `export fn writeJsonString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn readStringArray(alloc: std.mem.Allocator, cur: &mut JsonCursor): !&[]&[]u8;`
- `export fn deserializeRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex;`
- `export fn deserializeOptionRegex(alloc: std.mem.Allocator, json_str: &[]u8): !Regex?;`
- `export fn deserializeRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet;`
- `export fn deserializeOptionRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !RegexSet?;`
- `export fn deserializeRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex);`
- `export fn deserializeOptionRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(Regex)?;`
- `export fn deserializeRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex);`
- `export fn deserializeOptionRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(Regex)?;`
- `export fn deserializeBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex;`
- `export fn deserializeOptionBytesRegex(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegex?;`
- `export fn deserializeBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet;`
- `export fn deserializeOptionBytesRegexSet(alloc: std.mem.Allocator, json_str: &[]u8): !BytesRegexSet?;`
- `export fn deserializeBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex);`
- `export fn deserializeOptionBytesRegexVec(alloc: std.mem.Allocator, json_str: &[]u8): !std.ArrayList(BytesRegex)?;`
- `export fn deserializeBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex);`
- `export fn deserializeOptionBytesRegexMap(alloc: std.mem.Allocator, json_str: &[]u8): !std.StringHashMap(BytesRegex)?;`
- `export fn serializeRegex(alloc: std.mem.Allocator, re: Regex): ![]u8;`
- `export fn serializeOptionRegex(alloc: std.mem.Allocator, opt: Regex?): ![]u8;`
- `export fn serializeRegexSet(alloc: std.mem.Allocator, set: &RegexSet): ![]u8;`
- `export fn serializeOptionRegexSet(alloc: std.mem.Allocator, opt: (&RegexSet)?): ![]u8;`
- `export fn serializeRegexVec(alloc: std.mem.Allocator, items: &[]Regex): ![]u8;`
- `export fn serializeOptionRegexVec(alloc: std.mem.Allocator, opt: (&[]Regex)?): ![]u8;`
- `export fn serializeRegexMap(alloc: std.mem.Allocator, map: &std.StringHashMap(Regex)): ![]u8;`
- `export fn serializeBytesRegex(alloc: std.mem.Allocator, re: BytesRegex): ![]u8;`
- `export fn serializeOptionBytesRegex(alloc: std.mem.Allocator, opt: BytesRegex?): ![]u8;`
- `export fn serializeBytesRegexSet(alloc: std.mem.Allocator, set: &BytesRegexSet): ![]u8;`
- `export fn serializeOptionBytesRegexSet(alloc: std.mem.Allocator, opt: (&BytesRegexSet)?): ![]u8;`
- `export fn serializeBytesRegexVec(alloc: std.mem.Allocator, items: &[]BytesRegex): ![]u8;`
- `export fn serializeOptionBytesRegexVec(alloc: std.mem.Allocator, opt: (&[]BytesRegex)?): ![]u8;`
- `export fn serializeBytesRegexMap(alloc: std.mem.Allocator, map: &std.StringHashMap(BytesRegex)): ![]u8;`
- `export fn deserialize(comptime T: type, alloc: std.mem.Allocator, json_str: &[]u8): !T;`
- `export fn serialize(alloc: std.mem.Allocator, value: auto): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`serde_regex@1.2.0`)，许可证：MIT OR Apache-2.0
