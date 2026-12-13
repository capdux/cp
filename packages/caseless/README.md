[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# caseless

> Version: `0.12.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Caseless object set/get/has, very useful when working with HTTP headers.

## Install & Import

```bash
cap add caseless
```

```cp
import { caseless } from "caseless";
```

## Core Exported API

- `export class HeaderEntry`
- `export class Caseless`
- `export class Httpified`
- `export fn caseless(allocator: std.mem.Allocator): Caseless;`
- `export fn httpify(allocator: std.mem.Allocator, initial_headers: &[]HeaderEntry): !Httpified;`
