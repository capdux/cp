# svgo@4.1.0 (Agent Quickref)

> SVG Optimizer in pure CP (XAST parser/stringifier, SVG path & transform optimizers, CSS style engine, 50+ builtin optimization plugins) | License: MIT
> Import: `import { ... } from "svgo";` | Full types: `src/index.d.cp`

## Functions
- `export fn isBuiltinPlugin(name: &[]u8): bool;`
- `export fn getBuiltinPlugin(name: &[]u8): BuiltinPluginInfo?;`
- `export fn optimize(alloc: std.mem.Allocator, input: &[]u8, config: OptimizeConfig): !OptimizeResult;`
- `export fn optimizeWithLoadedConfig(alloc: std.mem.Allocator, input: &[]u8, loaded: &LoadedConfig): !OptimizeResult;`
