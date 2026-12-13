[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# difference

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Text diffing and assertion library using LCS (Changeset, Difference, lcs, merge, ANSI display) — 1:1 port of crates.io/difference

## Install & Import

```bash
cap add difference
```

```cp
import { appendBytes } from "difference";
```

## Core Exported API

- `export class Changeset`
- `export fn appendBytes(out: &mut []u8, s: &[]u8);`
- `export fn diff(orig: &[]u8, edit: &[]u8, split: &[]u8): Changeset;`
- `export fn checkDiffDistance(orig: &[]u8, edit: &[]u8, split: &[]u8, expected: i32): bool;`
- `export fn splitFromMode(mode: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`difference@2.0.0`) (https://github.com/johannhof/difference.rs), License: MIT
