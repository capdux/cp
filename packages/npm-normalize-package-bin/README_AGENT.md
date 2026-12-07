# npm-normalize-package-bin@6.0.0 (Agent Quickref)

> Turn any flavor of allowable package.json bin into a normalized object | License: ISC
> Import: `import { ... } from "npm-normalize-package-bin";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum BinFieldKind`

## Functions
- `export fn posixBasename(input: &[]u8): &[]u8;`
- `export fn posixJoinRootSlice(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn sanitizeBinKey(allocator: std.mem.Allocator, bin_key: &[]u8): ![]u8;`
- `export fn sanitizeBinTarget(allocator: std.mem.Allocator, target: &[]u8): ![]u8;`
- `export fn removeBin(allocator: std.mem.Allocator, pkg: PackageManifest): NormalizedPackage;`
- `export fn normalizeObject(allocator: std.mem.Allocator, pkg_name: (&[]u8)?, orig: &[]BinEntry): !NormalizedPackage;`
- `export fn normalizeString(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalizeArray(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
- `export fn normalize(allocator: std.mem.Allocator, pkg: PackageManifest): !NormalizedPackage;`
