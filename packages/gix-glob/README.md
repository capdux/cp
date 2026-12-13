[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-glob

> Version: `0.30.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing with glob pattern matching and search lists

## Install & Import

```bash
cap add gix-glob
```

```cp
import { parse } from "gix-glob";
```

## Core Exported API

- `export fn parse(text: &[]u8): Pattern?;`
