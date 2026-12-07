[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# psl

> 版本：`1.15.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Domain name parser based on the Public Suffix List (psl 1:1 port in pure CP)

## 安装与导入

```bash
cap add psl
```

```cp
import { errorMessage } from "psl";
```

## 核心导出 API

- `export enum PslErrorCode`
- `export fn errorMessage(code: PslErrorCode): &[]u8;`
- `export fn toAsciiLower(input: &[]u8, buf: []u8): &[]u8;`
- `export fn validate(input: &[]u8): PslErrorCode?;`
- `export fn findRule(domain: &[]u8, extra_rules: &[]&[]u8): PslRule?;`
- `export fn joinParts(alloc: std.mem.Allocator, parts: &[]&[]u8): !&[]u8;`
- `export fn parseWithRules(allocator: std.mem.Allocator, input: &[]u8, extra_rules: &[]&[]u8): !ParsedDomain;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedDomain;`
- `export fn get(allocator: std.mem.Allocator, input: &[]u8): !(&[]u8)?;`
- `export fn isValid(allocator: std.mem.Allocator, input: &[]u8): !bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`psl@1.15.0`)，许可证：MIT
