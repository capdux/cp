# xdg-basedir@5.1.0 (Agent Quickref)

> Get XDG Base Directory paths (xdgData, xdgConfig, xdgState, xdgCache, xdgRuntime, xdgDataDirectories, xdgConfigDirectories) | License: MIT
> Import: `import { ... } from "xdg-basedir";` | Full types: `src/index.d.cp`

## Functions
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn xdgData(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgConfig(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgState(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgCache(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgRuntime(allocator: std.mem.Allocator, env: XdgEnv): !([]u8)?;`
- `export fn xdgDataDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn xdgConfigDirectories(allocator: std.mem.Allocator, env: XdgEnv): ![][]u8;`
- `export fn freeDirectories(allocator: std.mem.Allocator, dirs: [][]u8);`
