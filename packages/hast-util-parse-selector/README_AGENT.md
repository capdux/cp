# hast-util-parse-selector@4.0.0 (Agent Quickref)

> hast utility to create an element from a simple CSS selector (#id.class1.class2) | License: MIT
> Import: `import { ... } from "hast-util-parse-selector";` | Full types: `src/index.d.cp`

## Functions
- `export fn parseSelector(alloc: std.mem.Allocator, selector: (&[]u8)?, default_tag_name: (&[]u8)?): !HastElement;`
- `export fn parseSelectorDefault(alloc: std.mem.Allocator, selector: (&[]u8)?): !HastElement;`
