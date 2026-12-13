[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# path-is-inside

> Version: `1.0.2` | License: `WTFPL OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Tests whether one path is inside another path

## Install & Import

```bash
cap add path-is-inside
```

```cp
import { pathIsInside } from "path-is-inside";
```

## Core Exported API

- `export fn pathIsInside(the_path: &[]u8, potential_parent: &[]u8): bool;`
- `export fn pathIsInsideWithPlatform(the_path: &[]u8, potential_parent: &[]u8, sep: u8, case_insensitive: bool): bool;`
- `export fn stripTrailingSep(the_path: &[]u8, sep: u8): &[]u8;`
