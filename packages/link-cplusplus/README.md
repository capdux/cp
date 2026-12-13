[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# link-cplusplus

> Version: `1.0.12` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Link libstdc++ or libc++ automatically or by explicit configuration on behalf of C++ library dependencies (migrated from crates.io/link-cplusplus)

## Install & Import

```bash
cap add link-cplusplus
```

```cp
import { resolveSelection } from "link-cplusplus";
```

## Core Exported API

- `export enum CppStdlib`
- `export fn resolveSelection(libstdcxx: bool, libcxx: bool, nothing: bool): CppStdlib;`
- `export fn isConflictingRequest(libstdcxx: bool, libcxx: bool, nothing: bool): bool;`
- `export fn defaultForHost(): &[]u8;`
