[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# directories-next

> Version: `2.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Platform-specific standard directory paths (BaseDirs, UserDirs, ProjectDirs) for Linux/XDG, macOS, Windows, and WASM — 1:1 port of crates.io/directories-next

## Install & Import

```bash
cap add directories-next
```

```cp
import { isAbsolutePosixPath } from "directories-next";
```

## Core Exported API

- `export enum Platform`
- `export class EnvSnapshot`
- `export class BaseDirs`
- `export class UserDirs`
- `export class ProjectDirs`
- `export fn isAbsolutePosixPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn isAbsoluteWindowsPath(p: (&[]u8)?): (&[]u8)?;`
- `export fn getEnvVar(key: [*:0]&u8!): (&[]u8)?;`
- `export fn joinWithSep(allocator: std.mem.Allocator, base: &[]u8, child: &[]u8, sep: u8): ![]u8;`
- `export fn popPosixParent(path: &[]u8): &[]u8;`
- `export fn freeOpt(allocator: std.mem.Allocator, p: ([]u8)?);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`directories-next@2.0.0`) (https://github.com/xdg-rs/dirs/tree/master/directories), License: MIT OR Apache-2.0
