# configstore@8.0.0 (Agent Quickref)

> Easily load and persist JSON config without thinking about where and how (npm/configstore 1:1 port in pure CP) | License: BSD-2-Clause
> Import: `import { ... } from "configstore";` | Full types: `src/index.d.cp`

## Functions
- `export fn isSafeFilename(id: &[]u8): bool;`
- `export fn getConfigDirectory(allocator: std.mem.Allocator, id: &[]u8, global_config_path: bool): ![]u8;`
- `export fn emptyObject(): JsonValue;`
- `export fn lookupDot(root: JsonValue, key: &[]u8): JsonValue?;`
- `export fn setDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8, value: JsonValue): !JsonValue;`
- `export fn deleteDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8): !JsonValue;`
