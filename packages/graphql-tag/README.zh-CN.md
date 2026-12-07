[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# graphql-tag

> 版本：`2.12.7` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

GraphQL query template tag with document caching, fragment deduplication, and loader query extraction.

## 安装与导入

```bash
cap add graphql-tag
```

```cp
import { isNormSep } from "graphql-tag";
```

## 核心导出 API

- `export fn isNormSep(c: u8): bool;`
- `export fn normalize(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn extractImports(allocator: std.mem.Allocator, source: &[]u8): ![]&[]u8;`
- `export fn containsStr(list: &[]&[]u8, needle: &[]u8): bool;`
- `export fn parseDefinitions(allocator: std.mem.Allocator, body: &[]u8): ![]DefinitionNode;`
