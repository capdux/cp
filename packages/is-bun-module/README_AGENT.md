# is-bun-module@2.0.0 (Agent Quickref)

> Check whether a module name is a built-in Bun module or Bun-implemented Node.js module for a given Bun version (migrated from npm/is-bun-module@2.0.0) | License: MIT
> Import: `import { ... } from "is-bun-module";` | Full types: `src/index.d.cp`

## Functions
- `export fn toSemVerStringified(input: &[]u8): !&[]u8;`
- `export fn satisfiesVersionRange(version: &[]u8, range: &[]u8): bool;`
- `export fn checkModule(module_name: &[]u8, modules: &[]ModuleSpec, bun_version: &[]u8): !bool;`
- `export fn getModules(allocator: std.mem.Allocator, modules: &[]ModuleSpec, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn isBunBuiltin(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn isImplementedNodeModule(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn isBunModule(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn getAllBunModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getBunModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getImplementedNodeModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getModuleVersionRange(module_name: &[]u8): (&[]u8)?;`
- `export fn hasBunPrefix(module_name: &[]u8): bool;`
- `export fn hasNodePrefix(module_name: &[]u8): bool;`
- `export fn countSupportedModules(bun_version: &[]u8): !usize;`
