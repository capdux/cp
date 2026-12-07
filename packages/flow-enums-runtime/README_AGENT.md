# flow-enums-runtime@0.0.6 (Agent Quickref)

> Meta Flow Enums runtime: Mirrored, cast, isValid, members, getName | License: MIT
> Import: `import { ... } from "flow-enums-runtime";` | Full types: `src/index.d.cp`

## Functions
- `export fn createEnum(allocator: std.mem.Allocator, entries: &[]EnumEntry): !FlowEnum;`
- `export fn Mirrored(allocator: std.mem.Allocator, member_names: &[]&[]u8): !FlowEnum;`
