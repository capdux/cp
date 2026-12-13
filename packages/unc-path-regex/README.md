[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unc-path-regex

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Regular expression for testing if a file path is a windows UNC file path.

## Install & Import

```bash
cap add unc-path-regex
```

```cp
import { uncPathRegex } from "unc-path-regex";
```

## Core Exported API

- `export fn uncPathRegex(): &[]u8;`
- `export fn matchUncPath(s: &[]u8): (&[]u8)?;`
- `export fn testUncPath(s: &[]u8): bool;`
