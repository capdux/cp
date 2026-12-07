# mkdirp-classic@0.5.3 (Agent Quickref)

> Mirror of mkdirp 0.5.x — recursively mkdir, like mkdir -p | License: MIT
> Import: `import { ... } from "mkdirp-classic";` | Full types: `src/index.d.cp`

## Functions
- `export fn mapErrno(err_code: i32): MkdirpError;`
- `export fn resolvePath(alloc: std.mem.Allocator, p: &[]u8): []u8 ! MkdirpError;`
- `export fn syncInternal(alloc: std.mem.Allocator, p: &[]u8, mode: u32, made_in: MadePath): MadePath ! MkdirpError;`
- `export fn sync(alloc: std.mem.Allocator, p: &[]u8, opts: Options): MadePath ! MkdirpError;`
- `export fn mkdirP(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
- `export fn mkdirp(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
