# jsonpath-plus@11.3.0 (Agent Quickref)

> Analyse, transform, and selectively extract data from JSON documents using JSONPath with extended operators, safe script evaluation, and JSON Pointer conversion | License: MIT
> Import: `import { ... } from "jsonpath-plus";` | Full types: `src/index.d.cp`

## Functions
- `export fn cloneAppendSeg(arena: std.mem.Allocator, base: &[]&[]u8, seg: &[]u8): !&[]&[]u8;`
- `export fn cloneAppendParent(arena: std.mem.Allocator, base: &[]&std.json.Value, p: &std.json.Value): !&[]&std.json.Value;`
- `export fn cloneJsonIntoArena(arena: std.mem.Allocator, jv: std.json.Value): !std.json.Value;`
