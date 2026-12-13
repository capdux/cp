[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# annotate-snippets

> Version: `0.12.18` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Format diagnostic reports, including highlighting snippets of text — 1:1 port of crates.io/annotate-snippets@0.12.18 in pure CP

## Install & Import

```bash
cap add annotate-snippets
```

```cp
import { normalizeUntrustedStr } from "annotate-snippets";
```

## Core Exported API

- `export fn normalizeUntrustedStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`annotate-snippets@0.12.18`) (https://github.com/rust-lang/annotate-snippets-rs), License: MIT OR Apache-2.0
