[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# escape-goat

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Escape a string for use in HTML or the inverse

## 安装与导入

```bash
cap add escape-goat
```

```cp
import { htmlEscape } from "escape-goat";
```

## 核心导出 API

- `export fn htmlEscape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn htmlUnescape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn renderTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string, escape: bool): ![]u8;`
- `export fn htmlEscapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
- `export fn htmlUnescapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
