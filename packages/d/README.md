[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d

> Version: `1.0.2` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Property descriptor factory

## Install & Import

```bash
cap add d
```

```cp
import { containsChar } from "d";
```

## Core Exported API

- `export class DescriptorFlags`
- `export class DataDescriptor`
- `export class AccessorDescriptor`
- `export fn containsChar(s: &[]u8, ch: u8): bool;`
- `export fn parseDataFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn parseAccessorFlags(flags: (&[]u8)?): DescriptorFlags;`
- `export fn d(flags: (&[]u8)?, value: JsonValue): DataDescriptor;`
- `export fn dDefault(value: JsonValue): DataDescriptor;`
- `export fn gs(flags: (&[]u8)?, getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
- `export fn gsDefault(getter: GetterFn?, setter: SetterFn?): AccessorDescriptor;`
