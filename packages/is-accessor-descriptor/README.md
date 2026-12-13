[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-accessor-descriptor

> Version: `3.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns true if a value has the characteristics of a valid JavaScript accessor descriptor

## Install & Import

```bash
cap add is-accessor-descriptor
```

```cp
import { isObject } from "is-accessor-descriptor";
```

## Core Exported API

- `export enum JsType`
- `export class PropEntry`
- `export class NamedDescriptor`
- `export fn isObject(kind: JsType): bool;`
- `export fn isAccessorDescriptor(entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isAccessorDescriptorProp(own_props: &[]NamedDescriptor, proto_props: &[]NamedDescriptor, key: &[]u8, check_proto: bool): bool;`
