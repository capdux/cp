# is-accessor-descriptor@3.0.6 (Agent Quickref)

> Returns true if a value has the characteristics of a valid JavaScript accessor descriptor | License: MIT
> Import: `import { ... } from "is-accessor-descriptor";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum JsType`

## Functions
- `export fn isObject(kind: JsType): bool;`
- `export fn isAccessorDescriptor(entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorProp(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool): bool;`
