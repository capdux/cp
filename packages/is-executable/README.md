[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-executable

> Version: `1.0.6` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if a path is an executable file — 1:1 port of crates.io/is_executable

## Install & Import

```bash
cap add is-executable
```

```cp
import { is_executable } from "is-executable";
```

## Core Exported API

- `export trait IsExecutable`
- `export class PathRef`
- `export fn is_executable(path: &[]u8): bool;`
- `export fn isExecutable(path: &[]u8): bool;`
- `export fn unixIsExecutable(path: &[]u8): bool;`
- `export fn pathExtension(path: &[]u8): (&[]u8)?;`
- `export fn matchesPathext(path: &[]u8, pathext: &[]u8): bool;`
- `export fn isValidWindowsBinaryType(binary_type: u32): bool;`
- `export fn windowsIsExecutable(path: &[]u8): bool;`
- `export fn wasmIsExecutable(_path: &[]u8): bool;`
