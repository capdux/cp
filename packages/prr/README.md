[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prr

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A better Object.defineProperty() descriptor configuration builder

## Install & Import

```bash
cap add prr
```

```cp
import { parseFlags } from "prr";
```

## Core Exported API

- `export class DescriptorOptions`
- `export class PropertyDescriptor`
- `export class PropertyStore`
- `export fn parseFlags(spec: &[]u8): DescriptorOptions;`
- `export fn makeOptions(value: JsonValue, opts: DescriptorOptions): PropertyDescriptor;`
- `export fn makeOptionsStr(value: JsonValue, spec: &[]u8): PropertyDescriptor;`
- `export fn prr(store: &mut PropertyStore, key: &[]u8, value: JsonValue, spec: &[]u8): !&mut PropertyStore;`
- `export fn prrOpts(store: &mut PropertyStore, key: &[]u8, value: JsonValue, opts: DescriptorOptions): !&mut PropertyStore;`
- `export fn prrMany(store: &mut PropertyStore, obj: JsonValue, spec: &[]u8): !&mut PropertyStore;`
