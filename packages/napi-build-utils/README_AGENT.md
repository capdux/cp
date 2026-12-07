# napi-build-utils@2.0.0 (Agent Quickref)

> Utilities for N-API native addon build version detection, package support checks, and best target selection (migrated from npm/napi-build-utils@2.0.0) | License: MIT
> Import: `import { ... } from "napi-build-utils";` | Full types: `src/index.d.cp`

## Functions
- `export fn isNapiRuntime(runtime: &[]u8): bool;`
- `export fn prebuildExists(prebuilds: &[]PrebuildTarget, napi_version: &[]u8): bool;`
- `export fn filterSupportedPrebuilds(allocator: std.mem.Allocator, env: NapiEnv, prebuilds: &[]PrebuildTarget): !std.ArrayList(PrebuildTarget);`
- `export fn getNapiBuildVersionStrings(allocator: std.mem.Allocator, env: NapiEnv): !std.ArrayList([]u8);`
