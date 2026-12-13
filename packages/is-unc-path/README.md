[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-unc-path

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns true if a filepath is a windows UNC file path.

## Install & Import

```bash
cap add is-unc-path
```

```cp
import { isUncPath } from "is-unc-path";
```

## Core Exported API

- `export error UncPathError { ExpectedString }`
- `export fn isUncPath(filepath: &[]u8): bool;`
- `export fn isUncPathOpt(filepath: (&[]u8)?): !bool;`
