[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# wildcard

> 版本：`2.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Very simple wildcard matching for strings, arrays, and key-value maps

## 安装与导入

```bash
cap add wildcard
```

```cp
import { matchHere } from "wildcard";
```

## 核心导出 API

- `export enum PartKind`
- `export fn matchHere(pat: &[]u8, str: &[]u8): bool;`
- `export fn matchWildPart(pat: &[]u8, str: &[]u8): bool;`
- `export fn classifyPart(part: &[]u8): WildcardPart;`
- `export fn splitParts(alloc: std.mem.Allocator, text: &[]u8, sep: (&[]u8)?): ![]&[]u8;`
- `export fn wildcard(alloc: std.mem.Allocator, pattern: &[]u8, input: &[]u8, separator: (&[]u8)?): !([]&[]u8)?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`wildcard@2.0.1`)，许可证：MIT
