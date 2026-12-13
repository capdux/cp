[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# terminal-link

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create clickable links in the terminal — 1:1 port of npm/terminal-link

## Install & Import

```bash
cap add terminal-link
```

```cp
import { parseMajorMinor } from "terminal-link";
```

## Core Exported API

- `export enum Target`
- `export class Options`
- `export class TerminalEnv`
- `export fn parseMajorMinor(ver: &[]u8): [2]u32;`
- `export fn supportsHyperlinksEnv(env: TerminalEnv): bool;`
- `export fn ansiLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn isSupported(): bool;`
- `export fn isStderrSupported(): bool;`
- `export fn terminalLink(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
- `export fn terminalLinkDefault(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8): []u8 ! AnyErr;`
- `export fn terminalLinkStderr(allocator: std.mem.Allocator, text: &[]u8, url: &[]u8, options: Options): []u8 ! AnyErr;`
