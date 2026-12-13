[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nullthrows

> Version: `1.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Assert that an optional value is non-null, returning the unwrapped value or an error

## Install & Import

```bash
cap add nullthrows
```

```cp
import { nullthrows } from "nullthrows";
```

## Core Exported API

- `export class NullError`
- `export fn nullthrows(comptime T: type, value: T?): T ! NullThrowsError;`
- `export fn nullthrowsWithMessage(comptime T: type, value: T?, message: (&[]u8)?, out_err: &mut NullError): T ! NullThrowsError;`
- `export fn nullthrowsStr(value: (&[]u8)?): &[]u8 ! NullThrowsError;`
