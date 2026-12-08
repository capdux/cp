# tsconfck@3.1.6 (Agent Quickref)

> Utility to find and parse tsconfig.json files with JSONC conversion, extends chains, ${configDir}, references, and caching | License: MIT
> Import: `import { ... } from "tsconfck";` | Full types: `src/index.d.cp`

## Functions
- `export fn emptyObject(): JsonValue;`
- `export fn isInList(list: &[]&[]u8, key: &[]u8): bool;`
- `export fn isJSConfig(config_file: &[]u8): bool;`
- `export fn applyJsConfigDefaults(allocator: std.mem.Allocator, tsconfig: JsonValue, config_file: &[]u8): !JsonValue;`
- `export fn normalizeTSConfig(allocator: std.mem.Allocator, tsconfig: JsonValue, dir: &[]u8): !JsonValue;`
- `export fn rebasePath(allocator: std.mem.Allocator, value: &[]u8, prepend_path: &[]u8): !&[]u8;`
- `export fn rebaseValue(allocator: std.mem.Allocator, key: &[]u8, value: JsonValue, prepend_path: &[]u8): !JsonValue;`
- `export fn extendTSConfig(allocator: std.mem.Allocator, extending_file: &[]u8, extending_cfg: JsonValue, extended_file: &[]u8, extended_cfg: JsonValue): !JsonValue;`
- `export fn checkCandidateFile(allocator: std.mem.Allocator, candidate: &[]u8): !([]u8)?;`
- `export fn resolveExtends(allocator: std.mem.Allocator, raw_extended: &[]u8, from_file: &[]u8): ![]u8;`
- `export fn parseFileRaw(allocator: std.mem.Allocator, tsconfig_file: &[]u8): !TSConfckExtendedEntry;`
- `export fn resolveExtendsList(allocator: std.mem.Allocator, ext_val: JsonValue, from_file: &[]u8): ![][]u8;`
- `export fn containsPath(paths: &[]&[]u8, target: &[]u8): bool;`
- `export fn parseExtends(allocator: std.mem.Allocator, result: &mut TSConfckParseResult): !void;`
- `export fn resolveReferencedTSConfigFiles(allocator: std.mem.Allocator, result: TSConfckParseResult, config_name: &[]u8): ![][]u8;`
- `export fn collectStringArray(allocator: std.mem.Allocator, val: JsonValue?): ![]&[]u8;`
- `export fn isIncluded(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !bool;`
- `export fn resolveSolutionTSConfig(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !TSConfckParseResult;`
- `export fn parseReferences(allocator: std.mem.Allocator, result: &mut TSConfckParseResult, options: TSConfckParseOptions): !void;`
- `export fn parse(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;`
- `export fn parseNative(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;`
