# open@5.4.5 (Agent Quickref)

> Open a path or URL using the system default or specified application across Unix, WSL, macOS, Windows, Haiku, Redox, and iOS — pure CP port of crates.io/open | License: MIT
> Import: `import { ... } from "open";` | Full types: `src/index.d.cp`

## Functions
- `export fn commandsForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8): !CommandList;`
- `export fn commands(alloc: std.mem.Allocator, path: &[]u8): !CommandList;`
- `export fn withCommandForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8, app: &[]u8): !OpenCommand;`
- `export fn withCommand(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !OpenCommand;`
- `export fn that(alloc: std.mem.Allocator, path: &[]u8): !void;`
- `export fn with(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;`
- `export fn thatDetachedWithTimeout(alloc: std.mem.Allocator, path: &[]u8, timeout_ms: u64): !void;`
- `export fn thatDetached(alloc: std.mem.Allocator, path: &[]u8): !void;`
- `export fn withDetached(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;`
