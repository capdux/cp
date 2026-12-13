[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ast-node

> 版本：`8.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

SWC AST node derive and attribute macro expanders (Spanned, DeserializeEnum, Encode, Decode, ast_node, ast_serde) (CP port of crates.io/ast_node)

## 安装与导入

```bash
cap add ast-node
```

```cp
import { expandAstNodeStructImpl } from "ast-node";
```

## 核心导出 API

- `export class AstNodeArgs`
- `export class EnumAstNodeOptions`
- `export fn expandAstNodeStructImpl(allocator: std.mem.Allocator, args: AstNodeArgs, input: DeriveInput): ![]u8;`
- `export fn expandAstSerde(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
- `export fn expandAstNode(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
