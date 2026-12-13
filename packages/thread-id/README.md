[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# thread-id

> Version: `5.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get a unique thread ID — 1:1 port of crates.io/thread-id

## Install & Import

```bash
cap add thread-id
```

```cp
import { activeBackend } from "thread-id";
```

## Core Exported API

- `export enum ThreadIdBackend`
- `export class ThreadId`
- `export fn activeBackend(): ThreadIdBackend;`
- `export fn get(): usize;`
- `export fn getInternal(): usize;`
- `export fn getAtomicFallback(): usize;`
- `export fn isSameThread(lhs: usize, rhs: usize): bool;`
