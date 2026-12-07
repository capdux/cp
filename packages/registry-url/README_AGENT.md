# registry-url@7.2.0 (Agent Quickref)

> Get the set npm registry URL for a package scope from .npmrc or environment variables (reuses cap:ini) | License: MIT
> Import: `import { ... } from "registry-url";` | Full types: `src/index.d.cp`

## Functions
- `export fn normalize(alloc: std.mem.Allocator, url: &[]u8): ![]u8;`
- `export fn registryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc_content: (&[]u8)?, npm_config_registry: (&[]u8)?, npm_config_registry_upper: (&[]u8)?): ![]u8;`
