# joycon@3.1.1 (Agent Quickref)

> Load config files upward from a working directory with caching, custom loaders, and package.json key support | License: MIT
> Import: `import { ... } from "joycon";` | Full types: `src/index.d.cp`

## Functions
- `export fn pathExistsSync(filepath: &[]u8): bool;`
- `export fn readFileSync(alloc: std.mem.Allocator, filepath: &[]u8): ![]u8;`
- `export fn extractPackageKeyJson(alloc: std.mem.Allocator, raw_json: &[]u8, key: &[]u8): !([]u8)?;`
- `export fn getRootPath(alloc: std.mem.Allocator, p: &[]u8): ![]u8;`
