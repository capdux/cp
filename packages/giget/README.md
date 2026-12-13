[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# giget

> Version: `3.3.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Download templates and git repositories with pleasure (CP port of unjs/giget)

## Install & Import

```bash
cap add giget
```

```cp
import { isProtoChar } from "giget";
```

## Core Exported API

- `export error GigetError { UnsupportedProvider, InvalidTemplateInfo, InvalidAuthToken, TarballNotFound, DestinationExists, DownloadFailed, MissingTemplateArg }`
- `export class ResolvedSource`
- `export class DownloadOptions`
- `export class DownloadResult`
- `export class CliArgs`
- `export fn isProtoChar(c: u8): bool;`
- `export fn resolveProviderSource(allocator: std.mem.Allocator, input: &[]u8, default_provider: &[]u8): !ResolvedSource;`
- `export fn cacheDirectory(allocator: std.mem.Allocator, xdg_cache_home: (&[]u8)?, home_dir: (&[]u8)?): ![]u8;`
- `export fn currentShell(env_shell: (&[]u8)?, is_windows: bool): &[]u8;`
- `export fn globMatch(pattern: &[]u8, text: &[]u8): bool;`
- `export fn matchesIgnorePatterns(path: &[]u8, patterns: &[]&[]u8): bool;`
- `export fn rewriteArchiveEntryPath(allocator: std.mem.Allocator, entry_path: &[]u8, subdir: &[]u8, ignore: &[]&[]u8): !([]u8)?;`
- `export fn resolveTemplate(allocator: std.mem.Allocator, input: &[]u8, options: DownloadOptions): !DownloadResult;`
- `export fn parseCliArgs(allocator: std.mem.Allocator, argv: &[]&[]u8): !CliArgs;`
