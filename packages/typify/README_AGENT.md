# typify@0.11.0 (Agent Quickref)

> Convert JSON Schema documents into strongly-typed definitions via TypeSpace and import_types — 1:1 port of crates.io/typify | License: Apache-2.0
> Import: `import { ... } from "typify";` | Full types: `src/index.d.cp`

## Types & Constants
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

## Functions
- `export fn acceptAsIdent(s: &[]u8): bool;`
- `export fn importTypes(schema_path: &[]u8, struct_builder: bool): TypeSpace;`
