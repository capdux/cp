# prebuild-install@7.1.3 (Agent Quickref)

> Prebuilt native binary URL resolver, cache manager, proxy config, and installer planner (npm/prebuild-install@7.1.3) | License: MIT
> Import: `import { ... } from "prebuild-install";` | Full types: `src/index.d.cp`

## Functions
- `export fn isUnsupportedElectron(opts: &RcConfig): bool;`
- `export fn isNodeAddonPath(entry_name: &[]u8): bool;`
- `export fn planInstall(allocator: std.mem.Allocator, pkg: &PackageMeta, opts: &RcConfig, env: &EnvConfig): !InstallPlan;`
