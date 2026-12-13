[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# xdg-home

> Version: `1.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the user's home directory as per XDG Specification (HOME env with POSIX getpwuid_r / Windows fallback)

## Install & Import

```bash
cap add xdg-home
```

```cp
import { geteuid } from "xdg-home";
```

## Core Exported API

- `export class CPasswd`
- `export class HomeEnv`
- `export fn geteuid(): u32;`
- `export fn getpwuid_r(uid: u32, pwd: &mut CPasswd, buf: [*]u8!, buflen: usize, result: &mut (&mut CPasswd)?): c_int;`
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn homeDir(allocator: std.mem.Allocator): !([]u8)?;`
- `export fn homeDirWithEnv(allocator: std.mem.Allocator, env: HomeEnv, allow_os_fallback: bool): !([]u8)?;`
- `export fn unixHomeDir(allocator: std.mem.Allocator): !([]u8)?;`
- `export fn win32HomeDir(allocator: std.mem.Allocator): !([]u8)?;`
- `export fn freeHomeDir(allocator: std.mem.Allocator, path: ([]u8)?);`
