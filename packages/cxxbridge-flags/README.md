[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cxxbridge-flags

> Version: `1.0.205` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compiler configuration of the cxx crate (1:1 port of crates.io/cxxbridge-flags)

## Install & Import

```bash
cap add cxxbridge-flags
```

```cp
import { selectStd } from "cxxbridge-flags";
```

## Core Exported API

- `export fn selectStd(cpp14: bool, cpp17: bool, cpp20: bool): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`cxxbridge-flags@1.0.205`) (https://github.com/dtolnay/cxx), License: MIT OR Apache-2.0
