[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# napi-build-utils

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Utilities for N-API native addon build version detection, package support checks, and best target selection (migrated from npm/napi-build-utils@2.0.0)

## Install & Import

```bash
cap add napi-build-utils
```

```cp
import { isNapiRuntime } from "napi-build-utils";
```

## Core Exported API

- `export class PrebuildTarget`
- `export class LogCollector`
- `export class NapiEnv`
- `export fn isNapiRuntime(runtime: &[]u8): bool;`
- `export fn prebuildExists(prebuilds: &[]PrebuildTarget, napi_version: &[]u8): bool;`
- `export fn filterSupportedPrebuilds(allocator: std.mem.Allocator, env: NapiEnv, prebuilds: &[]PrebuildTarget): !std.ArrayList(PrebuildTarget);`
- `export fn getNapiBuildVersionStrings(allocator: std.mem.Allocator, env: NapiEnv): !std.ArrayList([]u8);`
