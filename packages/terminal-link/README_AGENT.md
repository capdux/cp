# terminal-link@5.0.0 (Agent Quickref)

> Create clickable links in the terminal — 1:1 port of npm/terminal-link | License: MIT
> Import: `import { ... } from "terminal-link";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Target`

## Functions
- `export fn parseMajorMinor(ver: &[]u8): [2]u32;`
- `export fn supportsHyperlinksEnv(env: TerminalEnv): bool;`
- `export fn ansiLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn isSupported(): bool;`
- `export fn isStderrSupported(): bool;`
- `export fn terminalLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
- `export fn terminalLinkDefault(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn terminalLinkStderr(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
