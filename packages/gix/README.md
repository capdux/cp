[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix

> Version: `0.91.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

High-level pure-CP Git implementation (Repository, Config, Open/Discover/Init, Objects, Trees, References, HEAD, Commits, Revisions, Remotes, Clone, Status, Worktrees, Submodules, Dirwalk) — 1:1 port of crates.io/gix@0.91.0

## Install & Import

```bash
cap add gix
```

```cp
import { version } from "gix";
```

## Core Exported API

- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix@0.91.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
