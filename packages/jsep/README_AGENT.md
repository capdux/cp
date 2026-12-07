# jsep@1.6.0 (Agent Quickref)

> Tiny JavaScript expression parser (pure CP 1:1 port of npm jsep). | License: MIT
> Import: `import { ... } from "jsep";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseWithConfig(alloc: std.mem.Allocator, expr: &[]u8, config: &cfg.JsepConfig): ast.ParseResult ! ast.JsepError;`
- `export fn parse(alloc: std.mem.Allocator, expr: &[]u8): ast.ParseResult ! ast.JsepError;`
