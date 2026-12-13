[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-data-descriptor

> Version: `2.1.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns true if a value has the characteristics of a valid JavaScript data descriptor

## Install & Import

```bash
cap add is-data-descriptor
```

```cp
import { isObject } from "is-data-descriptor";
```

## Core Exported API

- `export enum JsType`
- `export class PropEntry`
- `export class NamedDescriptor`
- `export fn isObject(kind: JsType): bool;`
- `export fn isDataDescriptor(entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorVal(kind: JsType, entries: &[]PropEntry): bool;`
- `export fn isDataDescriptorProp(own_props: &[]NamedDescriptor, key: &[]u8): bool;`
