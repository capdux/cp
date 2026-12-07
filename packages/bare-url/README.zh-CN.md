[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# bare-url

> 版本：`2.7.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

WHATWG URL and URLSearchParams implementation for Bare / CP

## 安装与导入

```bash
cap add bare-url
```

```cp
import { parse } from "bare-url";
```

## 核心导出 API

- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): BareURL?;`
- `export fn canParse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): bool;`
- `export fn format(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8;`
