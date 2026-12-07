[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# forwarded-parse

> 版本：`2.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parse the HTTP Forwarded header field (RFC 7239)

## 安装与导入

```bash
cap add forwarded-parse
```

```cp
import { isDelimiter } from "forwarded-parse";
```

## 核心导出 API

- `export fn isDelimiter(code: u8): bool;`
- `export fn isTokenChar(code: u8): bool;`
- `export fn isPrint(code: u8): bool;`
- `export fn isExtended(code: u8): bool;`
- `export fn decode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: &[]u8, position: usize): ![]u8;`
- `export fn toLowerAscii(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn parseDetailed(allocator: std.mem.Allocator, header: &[]u8): !ParseResult;`
- `export fn parse(allocator: std.mem.Allocator, header: &[]u8): ForwardedList ! ParseErr;`
