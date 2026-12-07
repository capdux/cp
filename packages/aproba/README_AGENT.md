# aproba@2.1.0 (Agent Quickref)

> A ridiculously light-weight argument validator | License: ISC
> Import: `import { ... } from "aproba";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ArgKind`
- `export enum ErrorCode`

## Functions
- `export fn typeLabel(code: u8): (&[]u8)?;`
- `export fn matchesType(code: u8, kind: ArgKind): bool;`
- `export fn makeErr(code: ErrorCode, arg_index: usize, text: &[]u8): ValidationError;`
- `export fn addUnique(list: &mut [64][32]u8, lens: &mut [64]usize, count: &mut usize, schema: &[]u8);`
- `export fn validate(raw_schemas: &[]u8, args: &[]ArgKind): ValidationError?;`
