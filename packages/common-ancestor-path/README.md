[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# common-ancestor-path

> Version: `2.0.0` | License: `BlueOak-1.0.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Find the common ancestor of 2 or more paths on Windows or Unix (pure CP 1:1 port of npm common-ancestor-path).

## Install & Import

```bash
cap add common-ancestor-path
```

```cp
import { commonAncestorPairWithStyle } from "common-ancestor-path";
```

## Core Exported API

- `export fn commonAncestorPairWithStyle(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPathWithStyle(alloc: std.mem.Allocator, paths: &[]&[]u8, style: PathStyle): !([]u8)?;`
- `export fn commonAncestorPath(alloc: std.mem.Allocator, paths: &[]&[]u8): !([]u8)?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`common-ancestor-path@2.0.0`) (https://github.com/isaacs/common-ancestor-path), License: BlueOak-1.0.0
