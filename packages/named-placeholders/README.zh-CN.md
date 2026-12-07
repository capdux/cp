[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# named-placeholders

> 版本：`1.1.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compile named SQL placeholders (:name) to positional (?) or numbered ($1) parameters

## 安装与导入

```bash
cap add named-placeholders
```

```cp
import { isAlpha } from "named-placeholders";
```

## 核心导出 API

- `export fn isAlpha(c: u8): bool;`
- `export fn isDigit(c: u8): bool;`
- `export fn findNextParam(query: &[]u8, start_pos: usize): ParamMatch?;`
- `export fn parse(alloc: std.mem.Allocator, query: &[]u8): !ParseResult;`
- `export fn noTrailingColon(s: &[]u8): &[]u8;`
- `export fn joinTree(alloc: std.mem.Allocator, parsed: ParseResult, placeholder: &[]u8): !&[]u8;`
- `export fn lookupParam(params: &[]Param, key: &[]u8): &[]u8;`
- `export fn toArrayParams(alloc: std.mem.Allocator, sql: &[]u8, tokens: &[]&[]u8, params: (&[]Param)?): !CompileResult;`
- `export fn toNumbered(alloc: std.mem.Allocator, query: &[]u8, params: &[]Param): !CompileResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`named-placeholders@1.1.6`)，许可证：MIT
