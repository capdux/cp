# dependency-graph@1.0.0 (Agent Quickref)

> Simple dependency graph with topological sort and cycle detection. | License: MIT
> Import: `import { ... } from "dependency-graph";` | Full types: `src/index.d.cp`

## Functions
- `export fn findIndex(list: &[]&[]u8, target: &[]u8): usize?;`
- `export fn removeFromList(list: &mut std.ArrayListUnmanaged([]const u8), target: &[]u8);`
- `export fn formatCycleError(allocator: std.mem.Allocator, cycle_path: &[]&[]u8): ![]u8;`
