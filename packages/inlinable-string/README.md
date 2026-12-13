[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# inlinable-string

> Version: `0.1.15` | License: `Apache-2.0/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Small-string optimization (SSO) UTF-8 string storing up to 30 bytes inline on 64-bit platforms and spilling transparently to the heap

## Install & Import

```bash
cap add inlinable-string
```

```cp
import { example } from "inlinable-string";
```

## Core Exported API

- `export enum StorageKind`
- `export class InlinableString`
- `export class CharsIter`
