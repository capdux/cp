[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nuid

> Version: `0.7.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A highly performant unique identifier generator.

## Install & Import

```bash
cap add nuid
```

```cp
import { acquireGlobalLock } from "nuid";
```

## Core Exported API

- `export class NUIDStr`
- `export class NUID`
- `export fn acquireGlobalLock();`
- `export fn releaseGlobalLock();`
- `export fn next(): NUIDStr;`
