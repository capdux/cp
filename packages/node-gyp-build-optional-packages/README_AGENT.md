# node-gyp-build-optional-packages@5.2.2 (Agent Quickref)

> Prebuild binary resolver with optional platform package fallback (npm/node-gyp-build-optional-packages@5.2.2) | License: MIT
> Import: `import { ... } from "node-gyp-build-optional-packages";` | Full types: `src/index.d.cp`

## Functions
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
