[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# env-home

> Version: `0.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine the current user home directory via environment variables — 1:1 port of crates.io/env_home

## Install & Import

```bash
cap add env-home
```

```cp
import { readEnvNonEmpty } from "env-home";
```

## Core Exported API

- `export enum Platform`
- `export fn readEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn nonEmpty(opt: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDirWith(platform: Platform, home_val: (&[]u8)?, userprofile_val: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDir(): (&[]u8)?;`
