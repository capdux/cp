[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ipconfig

> Version: `0.3.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Network adapter IP/DNS/gateway/prefix inspection and computer DNS settings (CP port of crates.io/ipconfig)

## Install & Import

```bash
cap add ipconfig
```

```cp
import { getAdapters } from "ipconfig";
```

## Core Exported API

- `export fn getAdapters(allocator: std.mem.Allocator): ![]Adapter;`
- `export fn freeAdapters(allocator: std.mem.Allocator, adapters: []Adapter);`
