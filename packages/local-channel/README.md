[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# local-channel

> Version: `0.1.7` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Non-thread-safe multi-producer, single-consumer (MPSC) FIFO channel with local waker support

## Install & Import

```bash
cap add local-channel
```

```cp
import { Mpsc } from "local-channel";
```

## Core Exported API

- `export class LocalWaker`
- `export fn Mpsc(comptime T: type): type;`
