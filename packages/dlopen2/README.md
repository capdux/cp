[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dlopen2

> Version: `0.9.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Dynamic link library loading with raw, symbor, and wrapper APIs (CP port of crates.io/dlopen2)

## Install & Import

```bash
cap add dlopen2
```

```cp
import { openLibrary } from "dlopen2";
```

## Core Exported API

- `export fn openLibrary(allocator: std.mem.Allocator, name: &[]u8): !RawLibrary;`
- `export fn obtainAddressInfo(allocator: std.mem.Allocator, addr: &anyopaque): !AddressInfo;`
- `export fn bindSelfSymbols(allocator: std.mem.Allocator, specs: &[]SymbolSpec): !WrapperContainer;`
