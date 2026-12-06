[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unique-string

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate a unique random string (npm unique-string 1:1 port in pure CP)

## 安装与导入

```bash
cap add unique-string
```

```cp
import { encodeHexInto } from "unique-string";
```

## 核心导出 API

- `export fn encodeHexInto(raw_bytes: &[]u8, out: []u8): usize;`
- `export fn uniqueStringBuf(): [32]u8;`
- `export fn uniqueStringInto(out: []u8): []u8;`
- `export fn uniqueString(allocator: std.mem.Allocator): ![]u8;`
- `export fn uniqueStringWithLength(allocator: std.mem.Allocator, length: usize): ![]u8;`
- `export fn uniqueStringFromBytes(allocator: std.mem.Allocator, raw_bytes: &[]u8, length: usize): ![]u8;`
- `export fn isValidUniqueString(value: &[]u8): bool;`
