[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# os-info

> Version: `3.15.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect operating system type, version, edition, codename, bitness, and architecture in pure CP — 1:1 port of crates.io/os_info

## Install & Import

```bash
cap add os-info
```

```cp
import { get } from "os-info";
```

## Core Exported API

- `export fn get(alloc: std.mem.Allocator): !Info;`
