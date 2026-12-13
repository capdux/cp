[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# inflections

> Version: `1.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

String case & inflection transformations (camelCase, PascalCase, snake_case, kebab-case, Train-Case, CONSTANT_CASE, Title Case, sentence case, ordinalize/deordinalize) — 1:1 port of crates.io/inflections

## Install & Import

```bash
cap add inflections
```

```cp
import { convertCase } from "inflections";
```

## Core Exported API

- `export class Inflect`
- `export enum CaseStyle`
- `export fn convertCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): ![]u8;`
- `export fn isCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): !bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`inflections@1.1.1`) (https://docs.rs/inflections), License: MIT
