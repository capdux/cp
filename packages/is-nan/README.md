[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-nan

> Version: `1.3.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ES6-compliant shim for Number.isNaN - the global isNaN returns false positives

## Install & Import

```bash
cap add is-nan
```

```cp
import { isNaN } from "is-nan";
```

## Core Exported API

- `export fn isNaN(value: f64): bool;`
- `export fn isNaNF32(value: f32): bool;`
- `export fn isNaNValue(value: JsValue): bool;`
- `export fn isNaNJson(value: JsonValue): bool;`
- `export fn implementation(value: f64): bool;`
- `export fn getPolyfill(): IsNaNFn;`
- `export fn shim(): IsNaNFn;`
