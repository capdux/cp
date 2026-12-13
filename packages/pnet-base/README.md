[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pnet-base

> Version: `0.35.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fundamental types and MAC address utilities for libpnet

## Install & Import

```bash
cap add pnet-base
```

```cp
import { parseMacAddrErrDescription } from "pnet-base";
```

## Core Exported API

- `export class MacAddr`
- `export fn parseMacAddrErrDescription(err: ParseMacAddrErr): &[]u8;`
- `export fn parseHexByte(seg: &[]u8): u8 ! ParseMacAddrErr;`
