[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# css-color-keywords

> Version: `1.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A dictionary of CSS color keywords and their hex values (pure CP 1:1 port of npm css-color-keywords).

## Install & Import

```bash
cap add css-color-keywords
```

```cp
import { get } from "css-color-keywords";
```

## Core Exported API

- `export class CssColorKeyword`
- `export fn get(name: &[]u8): (&[]u8)?;`
- `export fn getIgnoreCase(name: &[]u8): (&[]u8)?;`
- `export fn has(name: &[]u8): bool;`
- `export fn count(): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`css-color-keywords@1.0.0`) (https://github.com/sonicdoe/css-color-keywords), License: ISC
