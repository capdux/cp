[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uluru

> Version: `3.1.0` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Servo's fixed-capacity zero-allocation inline LRU cache

## Install & Import

```bash
cap add uluru
```

```cp
import { LRUCache } from "uluru";
```

## Core Exported API

- `export fn LRUCache(comptime T: type, comptime N: usize): type;`
