[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ts-interface-checker

> Version: `1.0.2` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Runtime library to validate data against TypeScript interfaces, unions, intersections, tuples, enums, and literals (npm ts-interface-checker 1:1 port in pure CP)

## Install & Import

```bash
cap add ts-interface-checker
```

```cp
import { createCheckers } from "ts-interface-checker";
```

## Core Exported API

- `export class Checker`
- `export class CheckerSuite`
- `export fn createCheckers(allocator: std.mem.Allocator, entries: &[]NamedTypeEntry): !CheckerSuite;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`ts-interface-checker@1.0.2`) (https://github.com/gristlabs/ts-interface-checker), License: Apache-2.0
