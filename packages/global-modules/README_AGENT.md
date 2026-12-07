# global-modules@2.0.0 (Agent Quickref)

> The directory used by npm for globally installed packages | License: MIT
> Import: `import { ... } from "global-modules";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWinPlatform(env: PrefixEnv): bool;`
- `export fn resolveModulesFromPrefix(alloc: std.mem.Allocator, prefix: &[]u8, env: PrefixEnv): ![]u8;`
- `export fn getGlobalModules(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;`
- `export fn getPath(alloc: std.mem.Allocator): ![]u8;`
