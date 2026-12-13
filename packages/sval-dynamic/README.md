[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sval-dynamic

> Version: `2.22.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Object-safe type-erased wrappers for sval::Stream and sval::Value (1:1 port of crates.io/sval_dynamic)

## Install & Import

```bash
cap add sval-dynamic
```

```cp
import { eraseValue } from "sval-dynamic";
```

## Core Exported API

- `export fn eraseValue(val: &SvalValue): DynValue;`
- `export fn eraseStream(s: &mut DynStream): DynamicStream;`
- `export fn streamDynamic(ds: &mut DynamicStream, val: DynValue): SvalResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`sval_dynamic@2.22.0`) (https://github.com/sval-rs/sval), License: Apache-2.0 OR MIT
