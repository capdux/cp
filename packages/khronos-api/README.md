[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# khronos-api

> Version: `3.1.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Khronos OpenGL/EGL/WGL/GLX/ANGLE/WebGL specification registry descriptors (CP port of crates.io/khronos_api)

## Install & Import

```bash
cap add khronos-api
```

```cp
import { findSpec } from "khronos-api";
```

## Core Exported API

- `export class SpecDescriptor`
- `export fn findSpec(id: &[]u8): SpecDescriptor?;`
- `export fn isWebGlSpec(id: &[]u8): bool;`
