[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# beef

> Version: `0.5.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CP package beef

## Install & Import

```bash
cap add beef
```

```cp
import { Cow } from "beef";
```

## Core Exported API

- `export fn Cow(comptime T: type): type;`
- `export fn LeanCow(comptime T: type): type;`
- `export fn wideCowSize(): usize;`
- `export fn leanCowSize(): usize;`
- `export fn supportsLean(): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`beef@0.5.2`) (https://github.com/maciejhirsz/beef), License: MIT OR Apache-2.0
