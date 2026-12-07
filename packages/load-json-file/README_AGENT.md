# load-json-file@7.0.1 (Agent Quickref)

> Read and parse a JSON file with UTF-8 BOM stripping | License: MIT
> Import: `import { ... } from "load-json-file";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseJsonBuffer(allocator: std.mem.Allocator, raw: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFileSync(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
- `export fn loadJsonFile(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;`
