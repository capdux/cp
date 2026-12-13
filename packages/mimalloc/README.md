[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# mimalloc

> Version: `0.1.52` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

High-performance Mimalloc-style GlobalAlloc interface, aligned allocation, and heap stats in pure CP (1:1 port of crates.io/mimalloc)

## Install & Import

```bash
cap add mimalloc
```

```cp
import { global } from "mimalloc";
```

## Core Exported API

- `export class AllocStats`
- `export class MiMalloc`
- `export fn global(): &mut MiMalloc;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`mimalloc@0.1.52`) (https://github.com/purpleprotocol/mimalloc_rust), License: MIT
