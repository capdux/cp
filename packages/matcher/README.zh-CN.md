[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# matcher

> 版本：`7.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple wildcard matching (pure CP 1:1 port of npm matcher).

## 安装与导入

```bash
cap add matcher
```

```cp
import { splitOnWildcards } from "matcher";
```

## 核心导出 API

- `export fn splitOnWildcards(alloc: std.mem.Allocator, pattern: &[]u8): ![][]u8;`
- `export fn matchesParts(input: &[]u8, parts: &[]&[]u8): bool;`
- `export fn normalizeCase(alloc: std.mem.Allocator, input: &[]u8, case_sensitive: bool): ![]u8;`
- `export fn matcher(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): ![]&[]u8;`
- `export fn isMatch(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): !bool;`
- `export fn isMatchOne(alloc: std.mem.Allocator, input: &[]u8, pattern: &[]u8, options: MatcherOptions): !bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`matcher@7.0.0`)，许可证：MIT
