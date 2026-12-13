[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# naga

> Version: `31.0.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Shader translation and validation infrastructure (WGSL, GLSL, SPIR-V, HLSL, MSL) — 1:1 port of crates.io/naga@31.0.1

## Install & Import

```bash
cap add naga
```

```cp
import { version } from "naga";
```

## Core Exported API

- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`naga@31.0.1`) (https://github.com/gfx-rs/wgpu), License: MIT OR Apache-2.0
