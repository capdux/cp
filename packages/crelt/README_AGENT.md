# crelt@1.0.7 (Agent Quickref)

> Compact declarative DOM/HTML element node builder | License: MIT
> Import: `import { ... } from "crelt";` | Full types: `src/index.d.cp`

## Functions
- `export fn add(alloc: std.mem.Allocator, elt: &mut Element, child: Child): !void;`
- `export fn crelt(alloc: std.mem.Allocator, tag: string, attrs: &[]Attr, children: &[]Child): !&mut Element;`
