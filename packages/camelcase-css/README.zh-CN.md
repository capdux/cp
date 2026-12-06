[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# camelcase-css

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert a kebab-cased CSS property into a camelCased DOM property (npm camelcase-css 1:1 port in pure CP)

## 安装与导入

```bash
cap add camelcase-css
```

```cp
import { isWordChar } from "camelcase-css";
```

## 核心导出 API

- `export fn isWordChar(ch: u8): bool;`
- `export fn toLowerAscii(ch: u8): u8;`
- `export fn toUpperAscii(ch: u8): u8;`
- `export fn eqlLowerAscii(input: &[]u8, lower_literal: &[]u8): bool;`
- `export fn startsWithLowerAscii(input: &[]u8, lower_prefix: &[]u8): bool;`
- `export fn camelCaseCssBuf(property: &[]u8, out: []u8): &[]u8;`
- `export fn camelCaseCss(allocator: std.mem.Allocator, property: &[]u8): ![]u8;`
- `export fn camelCaseCSS(allocator: std.mem.Allocator, property: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`camelcase-css@2.0.1`)，许可证：MIT
