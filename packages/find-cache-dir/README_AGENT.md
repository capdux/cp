# find-cache-dir@6.0.0 (Agent Quickref)

> Finds the common standard cache directory (node_modules/.cache/<name>) respecting CACHE_DIR, files common path prefix, pkg-dir, and writability. | License: MIT
> Import: `import { ... } from "find-cache-dir";` | Full types: `src/index.d.cp`

## Functions
- `export fn isIgnoredEnvVal(val: &[]u8): bool;`
- `export fn isWritable(path: &[]u8): bool;`
- `export fn useDirectory(dir: &[]u8, create_dir: bool): &[]u8;`
- `export fn findPkgDir(start: &[]u8, out: []u8): (&[]u8)?;`
- `export fn getNodeModuleDirectory(directory: &[]u8, buf: []u8): (&[]u8)?;`
- `export fn findCacheDirectory(opts: FindCacheDirOptions, out: []u8): (&[]u8)?;`
