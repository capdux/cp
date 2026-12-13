[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dlv

> Version: `1.1.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safely get a dot-notated path within a nested object, with ability to return a default if the full key path does not exist or the value is undefined (npm dlv 1:1 port in pure CP)

## Install & Import

```bash
cap add dlv
```

```cp
import { dlvStrEq } from "dlv";
```

## Core Exported API

- `export enum ValueKind`
- `export class Entry`
- `export class Value`
- `export fn dlvStrEq(a: string, b: string): bool;`
- `export fn parseIndex(seg: string): usize?;`
- `export fn stepProperty(cur: Value, segment: string): Value;`
- `export fn dlv(obj: Value?, key: string, def: Value?): Value?;`
- `export fn dlvPath(obj: Value?, path: &[]string, def: Value?): Value?;`
- `export fn dlvString(obj: Value?, key: string, def: string): string;`
- `export fn dlvInt(obj: Value?, key: string, def: i64): i64;`
- `export fn dlvFloat(obj: Value?, key: string, def: f64): f64;`
- `export fn dlvBool(obj: Value?, key: string, def: bool): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`dlv@1.1.3`) (https://github.com/developit/dlv), License: MIT
