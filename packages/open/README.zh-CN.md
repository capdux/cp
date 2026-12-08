[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# open

> 版本：`5.4.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Open a path or URL using the system default or specified application across Unix, WSL, macOS, Windows, Haiku, Redox, and iOS — pure CP port of crates.io/open

## 安装与导入

```bash
cap add open
```

```cp
import { commandsForPlatform } from "open";
```

## 核心导出 API

- `export fn commandsForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8): !CommandList;`
- `export fn commands(alloc: std.mem.Allocator, path: &[]u8): !CommandList;`
- `export fn withCommandForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8, app: &[]u8): !OpenCommand;`
- `export fn withCommand(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !OpenCommand;`
- `export fn that(alloc: std.mem.Allocator, path: &[]u8): !void;`
- `export fn with(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;`
- `export fn thatDetachedWithTimeout(alloc: std.mem.Allocator, path: &[]u8, timeout_ms: u64): !void;`
- `export fn thatDetached(alloc: std.mem.Allocator, path: &[]u8): !void;`
- `export fn withDetached(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`open@5.4.5`)，许可证：MIT
