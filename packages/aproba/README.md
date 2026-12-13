[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# aproba

> Version: `2.1.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A ridiculously light-weight argument validator

## Install & Import

```bash
cap add aproba
```

```cp
import { typeLabel } from "aproba";
```

## Core Exported API

- `export enum ArgKind`
- `export enum ErrorCode`
- `export class ValidationError`
- `export fn typeLabel(code: u8): (&[]u8)?;`
- `export fn matchesType(code: u8, kind: ArgKind): bool;`
- `export fn makeErr(code: ErrorCode, arg_index: usize, text: &[]u8): ValidationError;`
- `export fn addUnique(list: &mut [64][32]u8, lens: &mut [64]usize, count: &mut usize, schema: &[]u8);`
- `export fn validate(raw_schemas: &[]u8, args: &[]ArgKind): ValidationError?;`
