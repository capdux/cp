[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# js-cookie

> 版本：`3.0.8` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

RFC 6265 cookie parser, serializer, and jar with attributes & percent-encoding converter — 1:1 port of npm/js-cookie

## 安装与导入

```bash
cap add js-cookie
```

```cp
import { hexVal } from "js-cookie";
```

## 核心导出 API

- `export fn hexVal(ch: u8): u8?;`
- `export fn isUnreservedUriComponent(ch: u8): bool;`
- `export fn encodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodePercentSequences(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn defaultConverterRead(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn defaultConverterWrite(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn encodeCookieName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn formatUtcDate(allocator: std.mem.Allocator, unix_ms: i64): ![]u8;`
- `export fn beforeSemicolon(val: &[]u8): &[]u8;`
- `export fn freeCookieEntries(allocator: std.mem.Allocator, entries: []CookieEntry);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`js-cookie@3.0.8`)，许可证：MIT
