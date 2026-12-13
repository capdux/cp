[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# mkdirp-classic

> Version: `0.5.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Mirror of mkdirp 0.5.x — recursively mkdir, like mkdir -p

## Install & Import

```bash
cap add mkdirp-classic
```

```cp
import { mapErrno } from "mkdirp-classic";
```

## Core Exported API

- `export fn mapErrno(err_code: i32): MkdirpError;`
- `export fn resolvePath(alloc: std.mem.Allocator, p: &[]u8): []u8 ! MkdirpError;`
- `export fn syncInternal(alloc: std.mem.Allocator, p: &[]u8, mode: u32, made_in: MadePath): MadePath ! MkdirpError;`
- `export fn sync(alloc: std.mem.Allocator, p: &[]u8, opts: Options): MadePath ! MkdirpError;`
- `export fn mkdirP(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
- `export fn mkdirp(alloc: std.mem.Allocator, p: &[]u8, opts: Options, cb: Callback?);`
