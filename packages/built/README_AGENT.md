# built@0.9.0 (Agent Quickref)

> Provides a crate with information from the time it was built (CI, env, git, dependencies, RFC 2822 build time) — pure CP port of crates.io/built | License: MIT
> Import: `import { ... } from "built";` | Full types: `src/index.d.cp`

## Functions
- `export fn writeBuiltToBuffer(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions): ![]u8;`
- `export fn writeBuiltFileWithOpts(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions, dst_path: &[]u8): !void;`
