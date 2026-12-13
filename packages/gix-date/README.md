[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-date

> Version: `0.19.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project parsing dates the way git does — 1:1 port of crates.io/gix-date

## Install & Import

```bash
cap add gix-date
```

```cp
import { parse } from "gix-date";
```

## Core Exported API

- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, now: ZonedDateTime?): ParseTimeResult;`
