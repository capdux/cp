[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# webbrowser

> 版本：`1.2.8` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cross-platform library to open URLs and local files in web browsers with consistent behavior — 1:1 port of crates.io/webbrowser

## 安装与导入

```bash
cap add webbrowser
```

```cp
import { open } from "webbrowser";
```

## 核心导出 API

- `export fn open(alloc: std.mem.Allocator, url: &[]u8): WebbrowserError;`
- `export fn openBrowser(alloc: std.mem.Allocator, browser: Browser, url: &[]u8): WebbrowserError;`
- `export fn openBrowserWithOptions(alloc: std.mem.Allocator, browser: Browser, url: &[]u8, options: BrowserOptions): WebbrowserError;`
- `export fn browserExists(alloc: std.mem.Allocator, browser: Browser): bool;`
- `export fn isBrowserAvailable(alloc: std.mem.Allocator): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`webbrowser@1.2.8`)，许可证：MIT OR Apache-2.0
