# is-data-descriptor@2.1.3 (Agent Quickref)

> Returns true if a value has the characteristics of a valid JavaScript data descriptor | License: MIT
> Import: `import { ... } from "is-data-descriptor";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum JsType`

## Functions
- `export fn isObject(kind: JsType): bool;`
- `export fn isDataDescriptor(entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorProp(own_props: &[]NamedDescriptor, key: &[]u8): bool;`
