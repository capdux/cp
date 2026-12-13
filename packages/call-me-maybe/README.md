[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# call-me-maybe

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Let your JS API users either give you a callback or receive a promise

## Install & Import

```bash
cap add call-me-maybe
```

```cp
import { next } from "call-me-maybe";
```

## Core Exported API

- `export class SettledResult`
- `export fn next(cb: Callback, err_msg: (&[]u8)?, value: (&[]u8)?);`
- `export fn maybe(cb: Callback?, settled: SettledResult): SettledResult?;`
