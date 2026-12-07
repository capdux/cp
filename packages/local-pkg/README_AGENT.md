# local-pkg@2.0.0 (Agent Quickref)

> Resolve local installed package directories and package.json metadata | License: MIT
> Import: `import { ... } from "local-pkg";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Platform`

## Functions
- `export fn parentDir(p: &[]u8): (&[]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn join3(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;`
- `export fn extractPkgName(spec: &[]u8): &[]u8;`
- `export fn normalizePlatform(p: []u8, platform: Platform): []u8;`
- `export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8, stopAt: (&[]u8)?): !([]u8)?;`
- `export fn searchPackageJSON(alloc: std.mem.Allocator, startPath: &[]u8): !([]u8)?;`
- `export fn tryResolveInDir(alloc: std.mem.Allocator, dir: &[]u8, name: &[]u8): !([]u8)?;`
- `export fn resolveModule(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;`
- `export fn getPackageJsonPath(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !([]u8)?;`
- `export fn isPackageExists(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): bool;`
- `export fn getPackageInfoSync(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;`
- `export fn getPackageInfo(alloc: std.mem.Allocator, name: &[]u8, options: PackageResolvingOptions): !PackageInfo?;`
- `export fn loadPackageJSONSync(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;`
- `export fn loadPackageJSON(alloc: std.mem.Allocator, cwd: &[]u8): !JsonValue?;`
- `export fn isPackageListedSync(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;`
- `export fn isPackageListed(alloc: std.mem.Allocator, name: &[]u8, cwd: &[]u8): !bool;`
