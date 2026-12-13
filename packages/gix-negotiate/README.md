[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-negotiate

> Version: `0.39.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Git fetch pack negotiation algorithms: Consecutive, Skipping, Noop, Algorithm, Action, Negotiator (1:1 port of crates.io/gix-negotiate)

## Install & Import

```bash
cap add gix-negotiate
```

```cp
import { getOrInsertCommit } from "gix-negotiate";
```

## Core Exported API

- `export class Flags`
- `export class Metadata`
- `export enum Algorithm`
- `export enum Action`
- `export class Noop`
- `export fn getOrInsertCommit(graph: &mut Graph, alloc: std.mem.Allocator, id: ObjectId): !(&mut NegotiateCommit)?;`
- `export fn window_size(transport_is_stateless: bool, current_window: usize?): usize;`
- `export fn windowSize(transport_is_stateless: bool, current_window: usize?): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-negotiate@0.39.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
