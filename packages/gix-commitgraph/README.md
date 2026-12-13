[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-commitgraph

> Version: `0.43.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Read, verify, and traverse git commit graphs (1:1 port of crates.io/gix-commitgraph)

## Install & Import

```bash
cap add gix-commitgraph
```

```cp
import { at } from "gix-commitgraph";
```

## Core Exported API

- `export fn at(alloc: std.mem.Allocator, path_str: &[]u8, object_hash: HashKind, alloc_limit_bytes: usize?): GraphResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-commitgraph@0.43.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
