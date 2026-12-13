[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# universal-user-agent

> Version: `7.0.3` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get a user agent string in both browser and Node/CP environments.

## Install & Import

```bash
cap add universal-user-agent
```

```cp
import { getUserAgentWith } from "universal-user-agent";
```

## Core Exported API

- `export fn getUserAgentWith(nav_ua: (&[]u8)?, ver: (&[]u8)?, plat: &[]u8, arch: &[]u8, buf: []u8): &[]u8;`
- `export fn getUserAgent(buf: []u8): &[]u8;`
