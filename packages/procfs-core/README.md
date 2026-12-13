[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# procfs-core

> Version: `0.18.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Core data structures and parsers for Linux /proc filesystem — pure CP port of crates.io/procfs-core

## Install & Import

```bash
cap add procfs-core
```

```cp
import { readProcFile } from "procfs-core";
```

## Core Exported API

- `export fn readProcFile(path: &[]u8): (&[]u8)?;`
