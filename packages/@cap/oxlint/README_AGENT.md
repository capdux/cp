# @cap/oxlint@1.0.0 (Agent Quickref)

> Oxlint (Oxc Rust parser + semantic + AST linter) native C-ABI bindings & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/oxlint";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn lint(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LintResult;`
- `export fn oxlintVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxlintPlugin(): TaskPlugin;`
