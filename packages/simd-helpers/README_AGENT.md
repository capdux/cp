# simd-helpers@0.1.1 (Agent Quickref)

> Helpers for compact SIMD dispatch: cold_for_target_arch and cold_for_target_feature cfg_attr expansion (migrated from crates.io/simd_helpers) | License: MIT
> Import: `import { ... } from "simd-helpers";` | Full types: `src/index.d.cp`

## Functions
- `export fn coldForTargetArch(allocator: std.mem.Allocator, attr_raw: &[]u8, item: &[]u8): ![]u8;`
- `export fn coldForTargetFeature(allocator: std.mem.Allocator, attr_raw: &[]u8, item: &[]u8): ![]u8;`
- `export fn coldFor(allocator: std.mem.Allocator, cfg_key: &[]u8, attr_raw: &[]u8, item: &[]u8): ![]u8;`
- `export fn parseStringList(allocator: std.mem.Allocator, attr_raw: &[]u8): !std.ArrayListUnmanaged([]const u8);`
- `export fn isColdOnHostArch(arches: &[]&[]u8): bool;`
- `export fn hostTargetArch(): &[]u8;`
- `export fn markColdBranch();`
- `export fn skipWs(s: &[]u8, start: usize): usize;`
