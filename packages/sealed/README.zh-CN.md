[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sealed

> 版本：`0.7.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Sealed trait pattern attribute expander (#[sealed], #[sealed(erase)], #[sealed(pub(crate))]) (migrated from crates.io/sealed)

## 安装与导入

```bash
cap add sealed
```

```cp
import { sealModuleName } from "sealed";
```

## 核心导出 API

- `export enum SealVisibility`
- `export fn sealModuleName(allocator: std.mem.Allocator, trait_ident: &[]u8): ![]u8;`
- `export fn expandSealedTrait(allocator: std.mem.Allocator, decl: TraitDecl, args: TraitArguments): ![]u8;`
- `export fn expandSealedImpl(allocator: std.mem.Allocator, decl: ImplDecl): ![]u8;`
- `export fn lastDoubleColon(s: &[]u8): usize?;`
- `export fn findTopLevelComma(s: &[]u8, start: usize): usize?;`
