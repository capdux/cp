[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# terminal-link

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create clickable links in the terminal — 1:1 port of npm/terminal-link

## 安装与导入

```bash
cap add terminal-link
```

```cp
import { parseMajorMinor } from "terminal-link";
```

## 核心导出 API

- `export enum Target`
- `export fn parseMajorMinor(ver: &[]u8): [2]u32;`
- `export fn supportsHyperlinksEnv(env: TerminalEnv): bool;`
- `export fn ansiLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn isSupported(): bool;`
- `export fn isStderrSupported(): bool;`
- `export fn terminalLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
- `export fn terminalLinkDefault(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn terminalLinkStderr(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
