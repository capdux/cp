[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-utils

> Version: `0.5.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utilities shared by gitoxide crates: backoff, btoi, buffers, cache, decode, interrupt, io pipe, iter, progress, rng, str — 1:1 port of crates.io/gix-utils

## Install & Import

```bash
cap add gix-utils
```

```cp
import { gitIsSpace } from "gix-utils";
```

## Core Exported API

- `export fn gitIsSpace(byte: u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-utils@0.5.3`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
