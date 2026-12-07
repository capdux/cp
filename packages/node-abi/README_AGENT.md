# node-abi@4.43.0 (Agent Quickref)

> Get the Node ABI for a given target and runtime, and vice versa (migrated from npm/node-abi@4.43.0) | License: MIT
> Import: `import { ... } from "node-abi";` | Full types: `src/index.d.cp`

## Functions
- `export fn isNumericString(s: &[]u8): bool;`
- `export fn sortByTargetLt(_: void, a: AbiTarget, b: AbiTarget): bool;`
- `export fn getStrField(obj: JsonValue, key: &[]u8): (&[]u8)?;`
- `export fn getBoolField(obj: JsonValue, key: &[]u8): bool;`
- `export fn getLtsActive(obj: JsonValue): bool;`
