[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# node-gyp-build-optional-packages

> 版本：`5.2.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Prebuild binary resolver with optional platform package fallback (npm/node-gyp-build-optional-packages@5.2.2)

## 安装与导入

```bash
cap add node-gyp-build-optional-packages
```

```cp
import { parseTuple } from "node-gyp-build-optional-packages";
```

## 核心导出 API

- `export fn parseTuple(allocator: std.mem.Allocator, name: &[]u8): !PlatformTuple?;`
- `export fn matchTuple(tuple: &PlatformTuple, platform: &[]u8, arch: &[]u8): bool;`
- `export fn compareTuples(a: &PlatformTuple, b: &PlatformTuple): i32;`
- `export fn parseTags(file: &[]u8): PrebuildTags?;`
- `export fn runtimeAgnostic(tags: &PrebuildTags): bool;`
- `export fn matchTags(tags: &PrebuildTags, env: &ResolveEnv): bool;`
- `export fn compareTags(a: &PrebuildTags, b: &PrebuildTags, runtime: &[]u8): i32;`
- `export fn matchBuild(name: &[]u8): bool;`
- `export fn optionalPackageName(allocator: std.mem.Allocator, packageName: &[]u8, platform: &[]u8, arch: &[]u8): ![]u8;`
- `export fn listDirNames(allocator: std.mem.Allocator, dirPath: &[]u8): ![][]u8;`
- `export fn freeStringList(allocator: std.mem.Allocator, list: [][]u8);`
- `export fn resolveFile(allocator: std.mem.Allocator, prebuildsDir: &[]u8, env: &ResolveEnv): !([]u8)?;`
- `export fn resolvePrebuilds(allocator: std.mem.Allocator, dir: &[]u8, env: &ResolveEnv): !([]u8)?;`
- `export fn resolve(allocator: std.mem.Allocator, dir: &[]u8, env: &ResolveEnv): !([]u8)?;`
- `export fn formatTargetInfo(allocator: std.mem.Allocator, env: &ResolveEnv): ![]u8;`
- `export fn envOverrideVarName(allocator: std.mem.Allocator, packageName: &[]u8): ![]u8;`
- `export fn isElectronEnv(): bool;`
- `export fn isMuslPlatform(platform: &[]u8): bool;`
