[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# isstream

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine if an object is a Stream, Readable, Writable, or Duplex

## Install & Import

```bash
cap add isstream
```

```cp
import { isStream } from "isstream";
```

## Core Exported API

- `export class StreamObject`
- `export fn isStream(obj: StreamObject): bool;`
- `export fn isReadable(obj: StreamObject): bool;`
- `export fn isWritable(obj: StreamObject): bool;`
- `export fn isDuplex(obj: StreamObject): bool;`
