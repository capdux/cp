[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# local-waker

> Version: `0.1.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Thread-local task wakeup synchronization primitive — pure CP port of crates.io/local-waker

## Install & Import

```bash
cap add local-waker
```

```cp
import { noopWake } from "local-waker";
```

## Core Exported API

- `export class Waker`
- `export class LocalWaker`
- `export fn noopWake(_ctx: usize);`
