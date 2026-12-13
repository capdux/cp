[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# typify

> 版本：`0.11.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert JSON Schema documents into strongly-typed definitions via TypeSpace and import_types — 1:1 port of crates.io/typify

## 安装与导入

```bash
cap add typify
```

```cp
import { acceptAsIdent } from "typify";
```

## 核心导出 API

- `export enum UnknownPolicy`
- `export enum TypeSpaceImpl`
- `export enum TypifyErrorKind`
- `export class TypifyError`
- `export class CrateVers`
- `export class TypeId`
- `export class TypeSpacePatch`
- `export class TypeSpaceSettings`
- `export class TypeEntry`
- `export class TypespaceView`
- `export class TypeSpace`
- `export fn acceptAsIdent(s: &[]u8): bool;`
- `export fn importTypes(schema_path: &[]u8, struct_builder: bool): TypeSpace;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`typify@0.11.0`)（https://github.com/oxidecomputer/typify），许可证：Apache-2.0
