[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# node-abi

> Version: `4.43.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the Node ABI for a given target and runtime, and vice versa (migrated from npm/node-abi@4.43.0)

## Install & Import

```bash
cap add node-abi
```

```cp
import { isNumericString } from "node-abi";
```

## Core Exported API

- `export class TargetRegistry`
- `export fn isNumericString(s: &[]u8): bool;`
- `export fn sortByTargetLt(_: void, a: AbiTarget, b: AbiTarget): bool;`
- `export fn getStrField(obj: JsonValue, key: &[]u8): (&[]u8)?;`
- `export fn getBoolField(obj: JsonValue, key: &[]u8): bool;`
- `export fn getLtsActive(obj: JsonValue): bool;`
