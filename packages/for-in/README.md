[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# for-in

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Iterate over the own enumerable properties of an object with early-stop callback

## Install & Import

```bash
cap add for-in
```

```cp
import { forIn } from "for-in";
```

## Core Exported API

- `export fn forIn(obj: JsonValue, cb: ForInCallback, ctx: CtxPtr): usize;`
