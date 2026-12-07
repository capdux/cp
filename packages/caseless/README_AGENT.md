# caseless@0.12.0 (Agent Quickref)

> Caseless object set/get/has, very useful when working with HTTP headers. | License: Apache-2.0
> Import: `import { ... } from "caseless";` | Full types: `src/index.d.cp`

## Functions
- `export fn caseless(allocator: std.mem.Allocator): Caseless;`
- `export fn httpify(allocator: std.mem.Allocator, initial_headers: &[]HeaderEntry): !Httpified;`
