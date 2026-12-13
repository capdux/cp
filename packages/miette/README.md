[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# miette

> Version: `7.6.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fancy diagnostic reporting library and protocol in pure CP — 1:1 port of crates.io/miette

## Install & Import

```bash
cap add miette
```

```cp
import { renderGraphical } from "miette";
```

## Core Exported API

- `export fn renderGraphical(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;`
- `export fn renderGraphicalAscii(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;`
- `export fn renderNarratable(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;`
- `export fn renderJson(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;`
- `export fn renderDebug(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;`
