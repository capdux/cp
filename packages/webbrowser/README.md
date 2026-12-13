[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# webbrowser

> Version: `1.2.8` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cross-platform library to open URLs and local files in web browsers with consistent behavior — 1:1 port of crates.io/webbrowser

## Install & Import

```bash
cap add webbrowser
```

```cp
import { open } from "webbrowser";
```

## Core Exported API

- `export fn open(alloc: std.mem.Allocator, url: &[]u8): WebbrowserError;`
- `export fn openBrowser(alloc: std.mem.Allocator, browser: Browser, url: &[]u8): WebbrowserError;`
- `export fn openBrowserWithOptions(alloc: std.mem.Allocator, browser: Browser, url: &[]u8, options: BrowserOptions): WebbrowserError;`
- `export fn browserExists(alloc: std.mem.Allocator, browser: Browser): bool;`
- `export fn isBrowserAvailable(alloc: std.mem.Allocator): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`webbrowser@1.2.8`) (https://github.com/amodm/webbrowser-rs), License: MIT OR Apache-2.0
