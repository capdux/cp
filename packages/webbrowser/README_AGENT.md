# webbrowser@1.2.8 (Agent Quickref)

> Cross-platform library to open URLs and local files in web browsers with consistent behavior — 1:1 port of crates.io/webbrowser | License: MIT OR Apache-2.0
> Import: `import { ... } from "webbrowser";` | Full types: `src/index.d.cp`

## Functions
- `export fn open(alloc: std.mem.Allocator, url: &[]u8): WebbrowserError;`
- `export fn openBrowser(alloc: std.mem.Allocator, browser: Browser, url: &[]u8): WebbrowserError;`
- `export fn openBrowserWithOptions(alloc: std.mem.Allocator, browser: Browser, url: &[]u8, options: BrowserOptions): WebbrowserError;`
- `export fn browserExists(alloc: std.mem.Allocator, browser: Browser): bool;`
- `export fn isBrowserAvailable(alloc: std.mem.Allocator): bool;`
