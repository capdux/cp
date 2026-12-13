[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# help-me

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Help command for CLI applications, partner of minimist and commist

## Install & Import

```bash
cap add help-me
```

```cp
import { isDirectory } from "help-me";
```

## Core Exported API

- `export class HelpMeOptions`
- `export class HelpFileEntry`
- `export class HelpMe`
- `export fn isDirectory(path: &[]u8): bool;`
- `export fn matchHelpPattern(relative: &[]u8, args: &[]&[]u8): bool;`
- `export fn matchFrom(s: &[]u8, pos: usize, args: &[]&[]u8, arg_idx: usize): bool;`
- `export fn normalizeDir(alloc: std.mem.Allocator, dir: &[]u8, platform: &[]u8): []u8 ! HelpMeError;`
- `export fn helpMe(opts: HelpMeOptions): HelpMe ! HelpMeError;`
- `export fn help(alloc: std.mem.Allocator, opts: HelpMeOptions, args: &[]&[]u8): []u8 ! HelpMeError;`
