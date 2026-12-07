# load-tsconfig@0.2.5 (Agent Quickref)

> Load tsconfig.json with JSONC stripping and extends resolution (npm load-tsconfig 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "load-tsconfig";` | Full types: `src/index.d.cp`

## Functions
- `export fn emptyObject(): JsonValue;`
- `export fn jsoncParse(allocator: std.mem.Allocator, raw: &[]u8): JsonValue;`
- `export fn joinDup(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ([]u8)?;`
- `export fn checkFileOrJson(allocator: std.mem.Allocator, candidate: &[]u8): ([]u8)?;`
- `export fn findUp(allocator: std.mem.Allocator, name: &[]u8, start_dir: &[]u8, stop_dir: (&[]u8)?): ([]u8)?;`
- `export fn resolveTsConfigFromFile(allocator: std.mem.Allocator, cwd: &[]u8, filename: &[]u8): ([]u8)?;`
- `export fn resolveTsConfigFromExtends(allocator: std.mem.Allocator, cwd: &[]u8, name: &[]u8): ([]u8)?;`
- `export fn findField(fields: []JsonField, key: &[]u8): JsonValue?;`
- `export fn mergeFields(allocator: std.mem.Allocator, base: []JsonField, over: []JsonField, drop_extends: bool): JsonValue;`
- `export fn mergeConfigs(allocator: std.mem.Allocator, base: JsonValue, over: JsonValue, drop_extends: bool): JsonValue;`
- `export fn resolveBaseUrl(allocator: std.mem.Allocator, data: JsonValue, config_dir: &[]u8): JsonValue;`
- `export fn loadTsConfigInternal(allocator: std.mem.Allocator, dir: &[]u8, name: &[]u8, is_extends: bool, depth: usize): TsConfigResult?;`
- `export fn loadTsConfig(allocator: std.mem.Allocator, dir: &[]u8, name: (&[]u8)?): TsConfigResult?;`
