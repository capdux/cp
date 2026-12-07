[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jsdoc-type-pratt-parser

> 版本：`9.5.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pratt parser for JSDoc, Closure, and TypeScript type expressions with AST traversal and stringification

## 安装与导入

```bash
cap add jsdoc-type-pratt-parser
```

```cp
import { parse } from "jsdoc-type-pratt-parser";
```

## 核心导出 API

- `export fn parse(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn tryParse(allocator: std.mem.Allocator, expression: &[]u8, modes: &[]ParseMode): !ParseResult;`
- `export fn tryParseDefault(allocator: std.mem.Allocator, expression: &[]u8): !ParseResult;`
- `export fn parseName(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn parseNamePath(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
