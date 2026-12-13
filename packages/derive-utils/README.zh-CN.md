[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# derive-utils

> 版本：`0.16.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Procedural macro helper for deriving traits on enums by delegating to variants (CP port of crates.io/derive_utils)

## 安装与导入

```bash
cap add derive-utils
```

```cp
import { quickDerive } from "derive-utils";
```

## 核心导出 API

- `export fn quickDerive(allocator: std.mem.Allocator, input: EnumInput, trait_path: &[]u8, supertrait_assoc_types: &[]&[]u8, trait_def: TraitDef): ![]u8;`
- `export fn deriveInherentMethods(allocator: std.mem.Allocator, data: EnumData, methods: &[]TraitMethodDef): ![]u8;`
- `export fn countAssociatedTypes(trait_def: TraitDef): usize;`
