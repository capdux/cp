[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# typify

> Version: `0.11.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert JSON Schema documents into strongly-typed definitions via TypeSpace and import_types — 1:1 port of crates.io/typify

## Install & Import

```bash
cap add typify
```

```cp
import { acceptAsIdent } from "typify";
```

## Core Exported API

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
## Upstream Source & License

- **Upstream**: `crates.io` (`typify@0.11.0`) (https://github.com/oxidecomputer/typify), License: Apache-2.0
