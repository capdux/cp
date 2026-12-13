[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# get-own-enumerable-property-symbols

> Version: `4.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Return an object's own enumerable symbol properties (ported from npm/get-own-enumerable-property-symbols@4.0.0)

## Install & Import

```bash
cap add get-own-enumerable-property-symbols
```

```cp
import { getOwnEnumerablePropertySymbols } from "get-own-enumerable-property-symbols";
```

## Core Exported API

- `export class SymbolProperty`
- `export fn getOwnEnumerablePropertySymbols(allocator: std.mem.Allocator, props: &[]SymbolProperty): ![]SymbolProperty;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`get-own-enumerable-property-symbols@4.0.0`) (https://github.com/mightyiam/get-own-enumerable-property-symbols), License: ISC
