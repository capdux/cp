# unicode-bom@2.0.3 (Agent Quickref)

> Unicode byte-order mark detection for files and byte arrays | License: Apache-2.0
> Import: `import { ... } from "unicode-bom";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Bom`

## Functions
- `export fn compareTailWithLen(slice: &[]u8, min_len: usize, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTailFrom(slice: &[]u8, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTail(slice: &[]u8, expected: &[]u8): bool;`
- `export fn detectBom(slice: &[]u8): Bom;`
- `export fn detectBomFromPath(path: &[]u8): !Bom;`
- `export fn stripBom(slice: &[]u8): &[]u8;`
