# os-tmpdir@2.0.0 (Agent Quickref)

> Node.js os.tmpdir() cross-platform temporary directory resolver (POSIX & Windows) | License: MIT
> Import: `import { ... } from "os-tmpdir";` | Full types: `src/index.d.cp`

## Functions
- `export fn getEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn stripTrailingSlash(path: &[]u8, is_windows: bool): &[]u8;`
- `export fn osTmpdirWithEnv(allocator: std.mem.Allocator, env: TmpdirEnv): ![]u8;`
- `export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;`
