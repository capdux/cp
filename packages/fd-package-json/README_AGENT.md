# fd-package-json@2.0.0 (Agent Quickref)

> Walk up directories to find and read the nearest package.json reusing cap:fs, cap:path, and cap:json (migrated from npm/fd-package-json@2.0.0) | License: MIT
> Import: `import { ... } from "fd-package-json";` | Full types: `src/index.d.cp`

## Functions
- `export fn fileExistsSync(path: &[]u8): bool;`
- `export fn fileExists(path: &[]u8): bool;`
- `export fn findPackagePathSync(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;`
- `export fn findPackagePath(allocator: std.mem.Allocator, cwd: &[]u8): !([]u8)?;`
- `export fn findPackageSync(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;`
- `export fn findPackage(allocator: std.mem.Allocator, cwd: &[]u8): !PackageJson?;`
