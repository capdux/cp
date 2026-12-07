# fn.name@1.1.0 (Agent Quickref)

> Extract names from functions | License: MIT
> Import: `import { ... } from "fn.name";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ValueKind`

## Functions
- `export fn defaultTypeName(kind: ValueKind): &[]u8;`
- `export fn extractTypeTag(raw_tag: &[]u8): &[]u8;`
- `export fn extractNameFromSource(source: &[]u8): &[]u8;`
- `export fn name(fn_meta: FnMeta): &[]u8;`
