# global-prefix@4.0.0 (Agent Quickref)

> Get the npm global path prefix from env, .npmrc config, npm binary, or platform defaults | License: MIT
> Import: `import { ... } from "global-prefix";` | Full types: `src/index.d.cp`

## Functions
- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn parseNpmrcPrefix(alloc: std.mem.Allocator, content: &[]u8): !([]u8)?;`
- `export fn tryConfigPath(alloc: std.mem.Allocator, config_path: &[]u8): ([]u8)?;`
- `export fn tryNpmPath(alloc: std.mem.Allocator): ([]u8)?;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn getPrefix(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8;`
