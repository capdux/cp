# v8-compile-cache-lib@3.0.1 (Agent Quickref)

> FileSystemBlobStore and NativeCompileCache for V8 bytecode caching (npm/v8-compile-cache-lib@3.0.1) | License: MIT
> Import: `import { ... } from "v8-compile-cache-lib";` | Full types: `src/index.d.cp`

## Functions
- `export fn appendJsonEntry(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), key: &[]u8, inv: &[]u8, start: usize, end: usize): !void;`
- `export fn appendJsonStr(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn stripShebang(content: &[]u8): &[]u8;`
- `export fn mkdirpSync(p: &[]u8): !void;`
- `export fn slashEscape(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn supportsCachedData(): bool;`
- `export fn getCacheDir(allocator: std.mem.Allocator): ![]u8;`
- `export fn getMainName(allocator: std.mem.Allocator): ![]u8;`
- `export fn install(allocator: std.mem.Allocator, opts: InstallOptions): !InstallHandle?;`
