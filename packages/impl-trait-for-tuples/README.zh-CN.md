[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# impl-trait-for-tuples

> 版本：`0.2.3` | 许可证：`Apache-2.0/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Attribute macro engine to implement traits for tuples in full-automatic and semi-automatic modes (CP port of crates.io/impl-trait-for-tuples)

## 安装与导入

```bash
cap add impl-trait-for-tuples
```

```cp
import { implForTuplesFull } from "impl-trait-for-tuples";
```

## 核心导出 API

- `export fn implForTuplesFull(allocator: std.mem.Allocator, args: &[]u8, def: TraitDef): ![]u8;`
- `export fn implForTuplesSemi(allocator: std.mem.Allocator, args: &[]u8, def: SemiImplDef): ![]u8;`
