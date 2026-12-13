[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# minijinja

> Version: `3.1.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A powerful but minimal dependency template engine for CP based on Jinja2 — 1:1 port of crates.io/minijinja@3.1.0

## Install & Import

```bash
cap add minijinja
```

```cp
import { render } from "minijinja";
```

## Core Exported API

- `export fn render(alloc: std.mem.Allocator, template_source: &[]u8, ctx: Val): Res([]u8);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`minijinja@3.1.0`) (https://github.com/mitsuhiko/minijinja), License: Apache-2.0
