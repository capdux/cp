[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fstream

> Version: `1.0.12` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Advanced filesystem streaming readers, writers, directory walkers, link handlers, and proxy streams (npm/fstream@1.0.12)

## Install & Import

```bash
cap add fstream
```

```cp
import { getType } from "fstream";
```

## Core Exported API

- `export fn getType(path: &[]u8, follow: bool): !EntryType;`
- `export fn createReader(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader;`
- `export fn createWriter(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter;`
- `export fn collect(allocator: std.mem.Allocator, path: &[]u8, entry_type: EntryType): StreamCollector;`
