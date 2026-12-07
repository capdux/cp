# rechoir@1.0.0 (Agent Quickref)

> Prepare a runtime environment to require files with different extensions. (npm rechoir 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "rechoir";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PrepareStatus`

## Functions
- `export fn getLongExtension(basename: &[]u8): (&[]u8)?;`
- `export fn getPossibleExtensions(allocator: std.mem.Allocator, long_ext: &[]u8): !std.ArrayListUnmanaged([]const u8);`
- `export fn extension(allocator: std.mem.Allocator, input: &[]u8): !std.ArrayListUnmanaged([]const u8)?;`
- `export fn normalize(module_name: &[]u8): LoaderConfig;`
- `export fn registerLoader(cwd: &[]u8, module_name: &[]u8, resolver: ResolveFn, reg_fn: RegisterFn?): Attempt;`
- `export fn findLoaders(extensions: &[]ExtensionMap, ext: &[]u8): (&[]LoaderConfig)?;`
- `export fn isRegistered(registered_exts: &[]&[]u8, ext: &[]u8): bool;`
- `export fn prepare(allocator: std.mem.Allocator, extensions: &[]ExtensionMap, registered_exts: &[]&[]u8, filepath: &[]u8, cwd: (&[]u8)?, resolver: ResolveFn, nothrow: bool): !PrepareResult;`
