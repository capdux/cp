[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# napi-build-utils

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utilities for N-API native addon build version detection, package support checks, and best target selection (migrated from npm/napi-build-utils@2.0.0)

## 安装与导入

```bash
cap add napi-build-utils
```

```cp
import { isNapiRuntime } from "napi-build-utils";
```

## 核心导出 API

- `export fn isNapiRuntime(runtime: &[]u8): bool;`
- `export fn prebuildExists(prebuilds: &[]PrebuildTarget, napi_version: &[]u8): bool;`
- `export fn filterSupportedPrebuilds(allocator: std.mem.Allocator, env: NapiEnv, prebuilds: &[]PrebuildTarget): !std.ArrayList(PrebuildTarget);`
- `export fn getNapiBuildVersionStrings(allocator: std.mem.Allocator, env: NapiEnv): !std.ArrayList([]u8);`
