[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# derive-getters

> Version: `0.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple boilerplate #[derive(Getters)] and #[derive(Dissolve)] generator (CP port of crates.io/derive-getters)

## Install & Import

```bash
cap add derive-getters
```

```cp
import { getters } from "derive-getters";
```

## Core Exported API

- `export fn getters(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn gettersAutoCopy(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn dissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
- `export fn deriveBoth(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8;`
- `export fn countGeneratedGetters(input: DeriveInput): usize;`
