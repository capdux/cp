[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# stack-trace

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Get v8 stack traces as an array of CallSite objects (npm stack-trace 1:1 port in pure CP)

## 安装与导入

```bash
cap add stack-trace
```

```cp
import { createParsedCallSite } from "stack-trace";
```

## 核心导出 API

- `export fn createParsedCallSite(properties: CallSiteProperties): CallSite;`
- `export fn isAsciiDigit(ch: u8): bool;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn hasColonWhitespace(s: &[]u8): bool;`
- `export fn isExcludedScheme(s: &[]u8): bool;`
- `export fn isDashedSeparator(line: &[]u8): bool;`
- `export fn parseSourceLocation(input: &[]u8): SourceLoc?;`
- `export fn parseAtLine(line: &[]u8): CallSite?;`
- `export fn parseStack(allocator: std.mem.Allocator, stack: &[]u8): ![]CallSite;`
- `export fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite;`
- `export fn getFromStack(allocator: std.mem.Allocator, stack: &[]u8, below_fn: (&[]u8)?): ![]CallSite;`
- `export fn get(allocator: std.mem.Allocator, below_fn: (&[]u8)?): ![]CallSite;`
