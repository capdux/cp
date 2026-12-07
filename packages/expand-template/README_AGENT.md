# expand-template@2.0.3 (Agent Quickref)

> Expand placeholders in a template string | License: (MIT OR WTFPL)
> Import: `import { ... } from "expand-template";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWhitespace(ch: u8): bool;`
- `export fn replacePlaceholder(alloc: std.mem.Allocator, input: &[]u8, left: &[]u8, right: &[]u8, key: &[]u8, value: &[]u8): ![]u8;`
- `export fn createExpander(opts: ExpandOptions?): TemplateExpander;`
- `export fn expandTemplate(alloc: std.mem.Allocator, template: &[]u8, values: &[]TemplateValue, opts: ExpandOptions?): ![]u8;`
