[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# eventsource-stream

> Version: `0.2.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A basic building block for building an Eventsource from a stream of bytes

## Install & Import

```bash
cap add eventsource-stream
```

```cp
import { parseAsciiDigitsU64 } from "eventsource-stream";
```

## Core Exported API

- `export class Event`
- `export class EventBuilder`
- `export class EventStream`
- `export fn parseAsciiDigitsU64(s: &[]u8): u64?;`
