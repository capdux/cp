# tmpl@1.0.5 (Agent Quickref)

> JavaScript micro-templating function ({key} interpolation) (npm tmpl 1:1 port in pure CP) | License: BSD-3-Clause
> Import: `import { ... } from "tmpl";` | Full types: `src/index.d.cp`

## Functions
- `export fn compile(str: &[]u8): CompiledTmpl;`
- `export fn tmpl(alloc: std.mem.Allocator, str: &[]u8, data: &[]Entry): ![]u8;`
