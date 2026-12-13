[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# split-on-first

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Split a string on the first occurrence of a given separator (pure CP 1:1 port of npm split-on-first).

## Install & Import

```bash
cap add split-on-first
```

```cp
import { splitOnFirst } from "split-on-first";
```

## Core Exported API

- `export class SplitPair`
- `export fn splitOnFirst(input: &[]u8, separator: &[]u8): SplitPair?;`
- `export fn splitOnFirstRegex(input: &[]u8, pattern: &[]u8): SplitPair?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`split-on-first@4.0.0`) (https://github.com/sindresorhus/split-on-first), License: MIT
