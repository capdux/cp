[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fd-slicer

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safely create multiple ReadStream or WriteStream objects from the same file descriptor. (npm fd-slicer 1:1 port in pure CP)

## Install & Import

```bash
cap add fd-slicer
```

```cp
import { createFromFd } from "fd-slicer";
```

## Core Exported API

- `export class SlicerOptions`
- `export class StreamOptions`
- `export class FdSlicer`
- `export class FdReadStream`
- `export class FdWriteStream`
- `export class BufferSlicer`
- `export class BufferReadStream`
- `export class BufferWriteStream`
- `export fn createFromFd(fd: FD, options: SlicerOptions): FdSlicer;`
- `export fn createFromBuffer(buffer: []u8, options: SlicerOptions): BufferSlicer;`
